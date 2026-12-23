# Targets: all (default), test, test-host, test-qemu, qemu, bin, size, flash, openocd, gdb,
#          qemu-gdb-server, qemu-gdb, analyze, format, format-check, clean.
# Variables: CONFIG=debug|release, CMSIS_DIR, SAN=1 (sanitizers for host tests),
#            SMOKE=1 (the QEMU build: semihosting, exits after four LED toggles).
TARGET    := {{project_slug}}
CONFIG    ?= debug
SMOKE     ?= 0
CMSIS_DIR ?= third_party/cmsis
CROSS     ?= arm-none-eabi-
HOSTCC    ?= cc
QEMU      ?= qemu-system-arm
OPENOCD   ?= openocd
GDB       ?= gdb-multiarch

ifeq ($(CONFIG),debug)
OPT := -Og
else ifeq ($(CONFIG),release)
OPT := -O2
else
$(error CONFIG must be debug or release)
endif

BUILD := build/$(CONFIG)
ifeq ($(SMOKE),1)
BUILD := build/qemu-$(CONFIG)
DEFS  := -DQEMU_SMOKE
endif
ELF := $(BUILD)/$(TARGET).elf

WARN     := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
INCLUDES := -Isrc/app -Isrc/bsp -Isrc/drivers -Isrc/startup
# -isystem: vendor headers are not held to this project's warning set.
CMSIS    := -isystem $(CMSIS_DIR)/core -isystem $(CMSIS_DIR)/device-stm32f4 -DSTM32F446xx
# Soft float: to use the FPU, switch to -mfloat-abi=hard -mfpu=fpv4-sp-d16 and enable CP10/CP11
# in Reset_Handler before any floating-point instruction runs.
CFLAGS   := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft $(WARN) $(OPT) -g3 -ffreestanding \
            -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -MMD -MP \
            $(INCLUDES) $(DEFS)
LDFLAGS  := -nostdlib -T linker/stm32f446re.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

SRCS := src/startup/startup.c src/app/main.c src/app/heartbeat.c src/bsp/board.c \
        src/drivers/example_led_uart.c
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)
CMSIS_DEVICE_HEADER := $(CMSIS_DIR)/device-stm32f4/stm32f446xx.h

# netduinoplus2 is an STM32F405: close enough for SysTick and USART2. It does not model RCC or
# GPIO. The second -serial option is USART2.
QEMU_FLAGS = -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
             -semihosting-config enable=on,target=native -kernel $(ELF)

HOST_CFLAGS := $(WARN) -g -Isrc/app
HOST_BUILD  := build/host
ifeq ($(SAN),1)
HOST_CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
HOST_BUILD  := build/host-san
endif

.PHONY: all test test-host test-qemu check-emulation qemu bin size flash openocd gdb \
        qemu-gdb-server qemu-gdb analyze format format-check clean
all: $(ELF)

$(CMSIS_DEVICE_HEADER):
	@echo "CMSIS headers not found in $(CMSIS_DIR): run scripts/fetch_cmsis.sh or set CMSIS_DIR" >&2
	@false

$(BUILD)/%.o: src/%.c Makefile | $(CMSIS_DEVICE_HEADER)
	@mkdir -p $(@D)
	$(CROSS)gcc $(CFLAGS) $(CMSIS) -c $< -o $@

$(ELF): $(OBJS) linker/stm32f446re.ld
	$(CROSS)gcc $(CFLAGS) $(OBJS) $(LDFLAGS) -lgcc -o $@

-include $(OBJS:.o=.d)

test: test-host test-qemu

test-host: $(HOST_BUILD)/test_heartbeat
	./$<

$(HOST_BUILD)/test_heartbeat: tests/test_heartbeat.c src/app/heartbeat.c src/app/heartbeat.h Makefile
	@mkdir -p $(HOST_BUILD)
	$(HOSTCC) $(HOST_CFLAGS) tests/test_heartbeat.c src/app/heartbeat.c -o $@

test-qemu:
	@$(MAKE) --no-print-directory SMOKE=1 check-emulation

check-emulation: all
	bash tests/check_output.sh tests/expected_output.txt $(QEMU) $(QEMU_FLAGS)

qemu:
	@$(MAKE) --no-print-directory SMOKE=1 all
	@$(MAKE) --no-print-directory SMOKE=1 run-emulator

.PHONY: run-emulator
run-emulator: all
	$(QEMU) $(QEMU_FLAGS)

qemu-gdb-server: all
	$(QEMU) $(QEMU_FLAGS) -S -gdb tcp:127.0.0.1:1234

# Build the same way as the server: make SMOKE=1 qemu-gdb-server / make SMOKE=1 qemu-gdb
qemu-gdb: all
	$(GDB) $(ELF) -x debug/qemu.gdb

bin: all
	$(CROSS)objcopy -O binary $(ELF) $(BUILD)/$(TARGET).bin
	$(CROSS)objcopy -O ihex $(ELF) $(BUILD)/$(TARGET).hex

size: all
	$(CROSS)size $(ELF)

flash: all
	@test "$(SMOKE)" != 1 || { echo "the SMOKE=1 image faults on a board; flash a normal build" >&2; false; }
	$(OPENOCD) -f debug/openocd.cfg -c "program $(ELF) verify reset exit"

openocd:
	$(OPENOCD) -f debug/openocd.cfg

gdb: all
	$(GDB) $(ELF) -x debug/board.gdb

analyze:
	cppcheck --error-exitcode=1 --std=c11 --enable=warning,style,portability \
	    --suppress=missingIncludeSystem --inline-suppr --quiet -Isrc/app -Isrc/bsp -Isrc/drivers \
	    -Isrc/startup src/app src/bsp src/drivers tests

FORMAT_FILES := $(wildcard src/*/*.[ch] tests/*.c)
format:
	clang-format -i $(FORMAT_FILES)
format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	rm -rf build
