#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#include "common.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include <webots/robot.h>
#include <webots/position_sensor.h>
#include <webots/motor.h>


void app_start_tasks(void)
{
    wb_robot_init();

    webots_time_step_ms = (int)wb_robot_get_basic_time_step();

    /* Récupère les dispositifs par leur nom dans le monde Webots. */
    hip = wb_robot_get_device("hip");
    horizontal_motor = wb_robot_get_device("horizontal_motor");

    if (webots_time_step_ms <= 0 || hip == 0 || horizontal_motor == 0)
    {
        fprintf(stderr,
                "Erreur : pas Webots, capteur 'hip' ou moteur "
                "'horizontal_motor' introuvable.\n");
        wb_robot_cleanup();
        return;
    }

    /* Le capteur sera actualisé au rythme du pas de simulation. */
    wb_position_sensor_enable(hip, webots_time_step_ms);

    QueueHandle_t xSampleQueue =
        xQueueCreate(1, sizeof(IMU_sample));

    xMotorCommandQueue =
        xQueueCreate(1, sizeof(MotorCommand_t));

    if (xSampleQueue == NULL || xMotorCommandQueue == NULL)
    {
        fprintf(stderr, "Erreur : création d'une file FreeRTOS impossible.\n");
        wb_robot_cleanup();
        return;
    }

    /* Contrôle : lire le pendule et calculer la force à appliquer. */
    if (xTaskCreate(prvQueueControlTask,
                    "Control",
                    configMINIMAL_STACK_SIZE,
                    (void *)xSampleQueue,
                    mainQUEUE_CONTROL_TASK_PRIORITY,
                    &xControlTaskHandle) != pdPASS)
    {
        fprintf(stderr, "Erreur : création de Control impossible.\n");
        wb_robot_cleanup();
        return;
    }

    /* Actionneur : transmettre la force calculée à Webots. */
    if (xTaskCreate(prvQueuePWMTask,
                    "PWM",
                    configMINIMAL_STACK_SIZE,
                    NULL,
                    mainQUEUE_PWM_TASK_PRIORITY,
                    NULL) != pdPASS)
    {
        fprintf(stderr, "Erreur : création de PWM impossible.\n");
        wb_robot_cleanup();
        return;
    }

    /* Télémétrie : afficher périodiquement la dernière mesure. */
    if (xTaskCreate(prvQueueTelemetryTask,
                    "Telemetry",
                    configMINIMAL_STACK_SIZE,
                    (void *)xSampleQueue,
                    mainQUEUE_TELEMETRY_TASK_PRIORITY,
                    NULL) != pdPASS)
    {
        fprintf(stderr, "Erreur : création de Telemetry impossible.\n");
        wb_robot_cleanup();
        return;
    }

    vTaskStartScheduler();

    /* Atteint seulement si le scheduler ne démarre pas ou s'arrête. */
    fprintf(stderr, "Le scheduler FreeRTOS s'est arrêté.\n");
    wb_robot_cleanup();
}

/*
 * Tâche de contrôle :
 * 1. Avance Webots d'un pas.
 * 2. Lit l'angle du pendule.
 * 3. Calcule angle, vitesse et force.
 * 4. Publie la mesure pour la télémétrie.
 * 5. Envoie la force à PWM et attend sa confirmation.
 */
static void prvQueueControlTask(void *vparameter)
{
    QueueHandle_t xSampleQueue = (QueueHandle_t)vparameter;

    IMU_sample sample;
    init_sample(&sample);

    const double dt_s = webots_time_step_ms / 1000.0;

    double previous_angle = 0.0;
    double integral_sum = 0.0;
    bool first_sample = true;

    for (;;)
    {
        /*
         * Cet appel synchronise capteurs et actionneurs avec Webots.
         * La commande moteur envoyée au tour précédent est appliquée ici.
         */
        if (wb_robot_step(webots_time_step_ms) == -1)
        {
            wb_motor_set_force(horizontal_motor, 0.0);
            wb_robot_cleanup();
            exit(EXIT_SUCCESS);
        }

        const double angle = wb_position_sensor_get_value(hip);
        const double delta = first_sample ? 0.0 : angle - previous_angle;

        if (first_sample)
            first_sample = false;

        sample.angle = (float)angle;
        sample.rate = (float)(delta / dt_s);
        sample.sequence_number++;
        sample.timestamp = (unsigned long)xTaskGetTickCount();
        sample.age = 0;

        /*
         * Correcteur de départ repris de l'exemple Webots.
         * Les gains sont à ajuster si le pendule ne se stabilise pas.
         */
        integral_sum += angle;
        double force = (50.0 * angle) + (4.0 * delta) + (2.0 * integral_sum);

        /* Limite la commande à la force maximale configurée dans Webots. */
        const double max_force = wb_motor_get_max_force(horizontal_motor);

        if (force > max_force)
            force = max_force;
        else if (force < -max_force)
            force = -max_force;

        /* La file d'une case conserve la mesure la plus récente. */
        xQueueOverwrite(xSampleQueue, &sample);

        MotorCommand_t command = {
            .force_n = force
        };

        /*
         * PWM reçoit la commande, l'envoie à Webots, puis notifie Control.
         * Cette attente garantit que la force est prête avant le prochain step.
         */
        xQueueSend(xMotorCommandQueue, &command, portMAX_DELAY);
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        previous_angle = angle;
    }
}

/*
 * Tâche PWM/actionneur :
 * attend une nouvelle force et la donne au moteur linéaire Webots.
 * Elle n'a pas de délai périodique propre : son rythme suit Control.
 */
static void prvQueuePWMTask(void *vparameter)
{
    (void)vparameter;
    MotorCommand_t command;

    for (;;)
    {
        if (xQueueReceive(xMotorCommandQueue,
                          &command,
                          portMAX_DELAY) == pdPASS)
        {
            wb_motor_set_force(horizontal_motor, command.force_n);

            /* Autorise Control à demander le pas Webots suivant. */
            xTaskNotifyGive(xControlTaskHandle);
        }
    }
}

/*
 * Tâche de télémétrie :
 * observe la file sans retirer la mesure, puis affiche à 10 Hz.
 */
static void prvQueueTelemetryTask(void *vparameter)
{
    QueueHandle_t xSampleQueue = (QueueHandle_t)vparameter;
    TickType_t next_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(100);

    IMU_sample sample;
    init_sample(&sample);

    for (;;)
    {
        if (xQueuePeek(xSampleQueue, &sample, 0) == pdPASS)
        {
            printf("angle=%+.4f rad, rate=%+.4f rad/s, sequence=%lu\n",
                   (double)sample.angle,
                   (double)sample.rate,
                   (unsigned long)sample.sequence_number);
        }
        else
        {
            printf("En attente de la première mesure Webots.\n");
        }

        vTaskDelayUntil(&next_wake, period);
    }
}

static void init_sample(IMU_sample *sample)
{
    sample->angle = 0.0f;
    sample->rate = 0.0f;
    sample->sequence_number = 0;
    sample->timestamp = 0;
    sample->age = 0;
}
