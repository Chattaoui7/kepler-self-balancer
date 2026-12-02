CC				:= gcc
BIN				:= kernel_firmware

BUILD_DIR		:= ./build
BUILD_DIR_ABS	:= $(abspath $(BUILD_DIR))

KERNEL_DIR		:= ../FreeRTOS-Kernel
INCLUDE_FILES	:= ./Inc
SOURCE_FILES 	:= $(wildcard src/*.c)

INCLUDE_DIRS 	:= -I${INCLUDE_FILES}
INCLUDE_DIRS	+= -I${KERNEL_DIR}/include
INCLUDE_DIRS	+= -I${KERNEL_DIR}/portable/ThirdParty/GCC/Posix
INCLUDE_DIRS	+= -I${KERNEL_DIR}/portable/ThirdParty/GCC/Posix/utils


SOURCE_FILES          += ${KERNEL_DIR}/portable/MemMang/heap_3.c

SOURCE_FILES          += ${KERNEL_DIR}/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c
SOURCE_FILES          += ${KERNEL_DIR}/portable/ThirdParty/GCC/Posix/port.c
SOURCE_FILES          += $(wildcard ${KERNEL_DIR}/*.c)

CFLAGS                :=    -ggdb3 -pthread 
LDFLAGS               :=    -ggdb3 -pthread -lm
CPPFLAGS              :=    $(INCLUDE_DIRS) -DBUILD_DIR=\"$(BUILD_DIR_ABS)\"
CPPFLAGS              +=    -D_WINDOWS_
CFLAGS				  +=	-Wall -Wformat

OBJ_FILES = $(SOURCE_FILES:%.c=$(BUILD_DIR)/%.o)

DEP_FILES = $(OBJ_FILES:%.o=%.d)

${BIN} : $(BUILD_DIR)/$(BIN)

${BUILD_DIR}/${BIN} : ${OBJ_FILES}
	-mkdir -p ${@D}
	$(CC) $^ ${LDFLAGS} -o $@

-include ${DEP_FILES}

${BUILD_DIR}/%.o : %.c Makefile
	-mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -c $< -o $@

.PHONY: clean run

run:
	$(BUILD_DIR)/$(BIN) > test_task.txt

clean:
	-rm -rf $(BUILD_DIR) && clear

GPROF_OPTIONS := --directory-path=$(INCLUDE_DIRS)