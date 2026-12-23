# Sources de ton application

C_SOURCES = my_controller.c
C_SOURCES += ../../src/app.c
C_SOURCES += ../../src/console.c

# Sources du noyau FreeRTOS

KERNEL_DIR = ../../FreeRTOS-Kernel
C_SOURCES += $(wildcard $(KERNEL_DIR)/*.c)
C_SOURCES += $(KERNEL_DIR)/portable/MemMang/heap_3.c
C_SOURCES += $(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/port.c
C_SOURCES += $(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c

# Headers de l'application, de FreeRTOS et du port POSIX

INCLUDE += -I../../Inc
INCLUDE += -I$(KERNEL_DIR)/include
INCLUDE += -I$(KERNEL_DIR)/portable/ThirdParty/GCC/Posix
INCLUDE += -I$(KERNEL_DIR)/portable/ThirdParty/GCC/Posix/utils

# Options utilisées par le port POSIX

CFLAGS += -pthread
LIBRARIES += -pthread -lm

.PHONY : clean 

# Fichier global fourni par Webots

include $(WEBOTS_HOME)/resources/Makefile.include

clean : 
	rm -rf build/	
