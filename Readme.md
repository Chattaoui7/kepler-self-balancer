# Contrôleur temps réel de robot auto-équilibré sous FreeRTOS

**Sous-titre :** conception, analyse du timing et portage Zephyr

**Objectif :** construire le firmware sous forme de tâches temps réel (contrôle, télémétrie, watchdog), prouver par la mesure son timing et son comportement fail-safe, puis le porter sur Zephyr pour comparer les deux RTOS (latence, gigue, mémoire).

**Environnement :** WSL2, port POSIX de FreeRTOS (pas de matériel pour l'instant).

---

# Partie 1 : Roadmap

| # | Phase | Livrable | Statut |
|---|---|---|---|
| 0 | Mise en place | Toolchain, build, debug VS Code, démo POSIX comprise | Fait |
| 1 | Conception | Tableau des tâches (taux, priorités, E/S), règles de conception | Fait |
| 2 | Baseline timing | Période du tick mesurée (moy. 1325 µs, min 168, max 4612) | Fait |
| 3 | IMU simulé | `IMU_read` (statut + pointeur), sinus + bruit sans état, table de pannes | Fait |
| 4 | Tâche de contrôle | Machine à états NORMAL / DEGRADED / SAFE, compteurs, `age` | En cours |
| 5 | File de messages | Queue de longueur 1 avec overwrite, contrôle → télémétrie | Presque fait |
| 6 | Télémétrie | 10 Hz, `xQueuePeek` timeout 0, compteur d'échantillons sautés | En cours |
| 7 | Watchdog | Heartbeat, timeout, état sûr, simulation du reset | À faire |
| 8 | Boucle de contrôle | Modèle de pendule inversé simulé + PID, reset de l'intégrateur | À faire |
| 9 | Validation | Tests d'injection de pannes, `diff` de runs, mode test avec `exit` | À faire |
| 10 | Portage Zephyr | `native_sim`, comparaison latence / jitter / mémoire | À faire |
| 11 | Matériel réel | ESP32 / STM32 / Pico, mesures réelles, comparaison avec la simulation | À faire |
| 12 | Documentation | README, diagramme d'états, résultats, commits propres | Continu |

## Reste à clore avant la phase 7

1. Phase 4 : `age` au maximum en SAFE, champ `valid`, deux seuils d'angle (hystérésis), constantes nommées, compteurs saturés.
2. Phase 6 : télémétrie bien à 10 Hz, affichage de `valid`, `age` et du nombre d'échantillons sautés.
3. Phase 5 : compter les `xQueueOverwrite` qui ne renvoient pas `pdPASS` (attendu : 0).
4. Mode test avec `exit`, pour que `make run` se termine seul.
5. Commit : `feat(control): add state machine and length-1 queue`.

## Questions ouvertes pour la phase 7 (watchdog)

1. Comment le contrôle dit-il « je suis vivant », et qui écrit le heartbeat ?
2. Comment le watchdog distingue-t-il « vivant » de « bloqué » ? (Un compteur qui change à chaque cycle, pas un simple drapeau.)
3. Quel timeout, par rapport aux périodes de 5 ms (contrôle) et 100 ms (watchdog) ?
4. Que fait-il en cas d'échec, sans watchdog matériel sur POSIX ? (Moteurs OFF puis reset simulé.)
5. Comment le tester ? (Injection d'un blocage volontaire de la tâche de contrôle.)

## Règles du projet

- Une seule tâche écrit chaque variable.
- Le contrôle n'attend jamais une tâche de priorité inférieure.
- Aucun `printf` dans la boucle de contrôle.
- On vérifie chaque valeur de retour.
- Sûr = moteurs coupés, jamais « garder la dernière valeur ».

---

# Partie 2 : Architecture et design

## 1. Vue d'ensemble du système

```
            ┌──────────────────────────┐
            │  IMU simulé (IMU_read)   │  fonction, pas une tâche
            │  sinus + bruit + pannes  │
            └────────────┬─────────────┘
                         │ statut + (angle, rate)
                         ▼
┌──────────────────────────────────────────────┐
│ Tâche CONTRÔLE  (prio 3, 200 Hz, 5 ms)       │
│ lit → machine à états → construit échantillon│
│ publie → met son heartbeat                   │
└───────┬──────────────────────────┬───────────┘
        │ xQueueOverwrite          │ heartbeat (compteur)
        ▼                          ▼
┌─────────────────┐       ┌─────────────────────────┐
│ Queue longueur 1│       │ Tâche WATCHDOG          │
│ (dernier échant)│       │ (prio 1, 10 Hz)         │
└───────┬─────────┘       │ lit le heartbeat        │
        │ xQueuePeek      │ si figé → moteurs OFF   │
        │ timeout 0       │ puis reset (simulé)     │
        ▼                 └─────────────────────────┘
┌──────────────────────────┐
│ Tâche TÉLÉMÉTRIE         │
│ (prio 2, 10 Hz, 100 ms)  │
│ affiche, compte les      │
│ échantillons sautés      │
└──────────────────────────┘
```

## 2. Tâches

| Tâche | Fréquence | Priorité | Entrée | Sortie |
|---|---|---|---|---|
| Contrôle | 200 Hz (5 ms) | 3 | `IMU_read` (statut, angle, rate) | Échantillon publié, PWM (plus tard), heartbeat |
| Télémétrie | 10 Hz (100 ms) | 2 | Dernier échantillon (peek) | Affichage / log |
| Watchdog | 10 Hz (100 ms) | 1 | Heartbeat du contrôle | Moteurs OFF, reset |
| Idle | - | 0 | - | `usleep` dans le hook |

- Pas de tâche moteur séparée (option A) : le contrôle écrit le PWM directement, ce qui évite un transfert et de la gigue.
- Timers logiciels désactivés (`configUSE_TIMERS = 0`).

## 3. Structure de l'échantillon (`IMU_sample`)

| Champ | Type | Écrit par | Rôle |
|---|---|---|---|
| `angle` | float (rad) | contrôle | Inclinaison |
| `rate` | float (rad/s) | contrôle | Vitesse angulaire |
| `timestamp` | uint32_t (ticks) | contrôle | Date de production |
| `sequence_number` | uint32_t | contrôle | Détecter les échantillons perdus |
| `age` | uint8_t | contrôle | Cycles depuis la dernière lecture fraîche (saturé) |
| `valid` | bool | contrôle | Dérivé de l'état : faux en SAFE |

## 4. Machine à états (propriété de la tâche de contrôle)

| Depuis | Vers | Condition (entrées uniquement) |
|---|---|---|
| NORMAL | DEGRADED | lecture échouée, compteur < 3 |
| DEGRADED | NORMAL | lecture OK |
| DEGRADED | SAFE | compteur d'échecs atteint 3 |
| NORMAL / DEGRADED | SAFE | angle > seuil d'entrée (0,30 rad) |
| SAFE | NORMAL | 10 lectures OK d'affilée et angle sous le seuil de sortie (≈ 0,28 rad) |

**Sorties par état :**

- **NORMAL :** données fraîches, `valid = true`, `age = 0`, moteurs autorisés.
- **DEGRADED :** dernières bonnes données, `valid = true`, `age` 1 ou 2.
- **SAFE :** angle et rate à zéro, `valid = false`, `age` au max, moteurs coupés, intégrateur PID réinitialisé.

**Compteurs :**

- `bad_streak` : échecs consécutifs (interne).
- `good_streak` : lectures bonnes d'affilée dans la plage (interne).
- `age` : publié.

Les transitions dépendent des **entrées** (statut de lecture, compteurs, angle). `valid` et l'état des moteurs sont des **sorties**.

## 5. Flux d'un cycle de contrôle

1. Attendre la période (`vTaskDelayUntil`, `xNextWakeTime` initialisé une fois avant la boucle).
2. Lire l'IMU dans `raw`.
3. Mettre à jour les compteurs.
4. Calculer le nouvel état.
5. Mettre à jour `last_good_sample` si lecture bonne et dans la plage.
6. Construire `pr` selon l'état (`raw`, `last_good_sample`, ou zéros).
7. Publier (`xQueueOverwrite`), vérifier le retour.
8. Mettre le heartbeat.

Rôle des trois structures : `raw` = entrée, `last_good_sample` = mémoire, `pr` = sortie publiée.

## 6. IMU simulé (`imu.c`)

- Interface proche d'un vrai driver : `IMU_read(cycle, *sample)` renvoie un statut, les données sortent par pointeur.
- Signal : sinus + bruit **sans état** (hash de `cycle` et du canal), donc reproductible et comparable entre runs. Le rate est la dérivée de l'angle.
- Pannes par table (début, longueur, statut), fenêtres semi-ouvertes `début <= cycle < début + longueur` :

| Début | Longueur | Statut |
|---|---|---|
| 100 | 1 | TIMEOUT |
| 200 | 2 | ERROR |
| 300 | 3 | ERROR |

- En panne : structure mise à zéro, le statut décide.

## 7. Décisions de conception clés

| Décision | Choix | Raison |
|---|---|---|
| Communication contrôle → télémétrie | Queue longueur 1 + overwrite | Dernière valeur seulement, jamais bloquant |
| Lecture | `xQueuePeek`, timeout 0 | Ne retire pas l'échantillon, n'attend pas |
| Passage du handle | Paramètre de tâche (cast) | Dépendances explicites |
| Création de la queue | Dans `main`, avant le scheduler | Handle valide pour toutes les tâches |
| Mode sûr | Récupération automatique, conditions strictes | Hystérésis, vérification physique, limite de répétitions |
| Priorités | Rate monotonic | Ordonnancement prévisible |

## 8. Règles de conception

- Single writer : une seule tâche écrit une variable.
- Le contrôle n'attend jamais une tâche de priorité inférieure (timeouts à 0).
- La donnée nulle n'est jamais fiable : le statut décide.
- Mode sûr = moteurs coupés, jamais « garder la dernière valeur ».
- Pas de `printf` ni d'E/S fichier dans la boucle de contrôle.
- Chaque valeur de retour est vérifiée.
- La récupération d'un capteur appartient au contrôle ; celle d'une tâche bloquée appartient au watchdog et au reset matériel.

## 9. Fichiers

| Fichier | Rôle |
|---|---|
| `sample.h` | Struct `IMU_sample`, enums de statut |
| `imu.h` / `imu.c` | IMU simulé, table de pannes, hash de bruit |
| `main.c` | Création queue et tâches, tâche de contrôle, télémétrie |
| `FreeRTOSConfig.h` | Config noyau (timers off, tick 1000 Hz) |
| `Makefile` | Build, cible `run` |

## 10. Résultats de mesure (baseline POSIX)

| Mesure | Valeur |
|---|---|
| Tick idéal | 1000 µs |
| Tick moyen mesuré | 1325 µs |
| Tick min / max | 168 µs / 4612 µs |
| Période tâche (5 ticks) | ≈ 5,9 ms en moyenne |

## 11. Limites connues

- Le port POSIX ne donne pas de vrai temps réel : il valide la logique, pas le timing.
- Le sinus de test (0,5 rad) dépasse le seuil SAFE : un vrai test de contrôle demandera un modèle de pendule simulé.