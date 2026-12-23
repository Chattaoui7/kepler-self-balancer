# Sources de ton application

SRC = ../../src

C_SOURCES = my_controller.c
C_SOURCES += $(wildcard $(SRC)/*.c)

# Sources du noyau FreeRTOS

KERNEL_DIR = ../../FreeRTOS-Kernel
C_SOURCES += $(wildcard $(KERNEL_DIR)/*.c)
C_SOURCES += $(KERNEL_DIR)/portable/MemMang/heap_3.c
C_SOURCES += $(KERNEL_DIR)/portable/MSVC-MingW/port.c

# Headers de l'application, de FreeRTOS et du port POSIX

INCLUDE += -I../../Inc 
INCLUDE += -I$(KERNEL_DIR)/include
INCLUDE += -I$(KERNEL_DIR)/portable/MSVC-MingW

# Options utilisées par le port POSIX

LIBRARIES += -lwinmm -lm

# Fichier global fourni par Webots

include $(WEBOTS_HOME)/resources/Makefile.include
