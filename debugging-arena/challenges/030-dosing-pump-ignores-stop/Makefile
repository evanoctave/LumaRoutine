# Dosing pump firmware (STM32F405 under QEMU, netduinoplus2).
#
#   make              build build/pump.elf
#   make run          bench demo: simulated STOP presses
#   make test         firmware test under QEMU; exit status 0 only when no request is lost
#   make gdb-server   QEMU halted with the demo image, waiting for gdb on :3333
#   make gdb-test     the same with the test image
#   make clean
CC      := arm-none-eabi-gcc
OPT     ?= -O1
QEMU    ?= qemu-system-arm
BUILD   := build

CFLAGS  := -mcpu=cortex-m4 -mthumb -std=c11 $(OPT) -g3 -ffreestanding -fno-builtin \
           -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -Iinclude -Ikit
LDFLAGS := -nostdlib -T kit/stm32f4_qemu.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments

# -icount makes simulated time follow the instruction count: the run is repeatable, and an
# interrupt can arrive between any two instructions.
QEMU_FLAGS = -M netduinoplus2 -display none -serial null -serial stdio -monitor none \
             -semihosting-config enable=on,target=native -icount shift=0,sleep=off

# `timeout` turns a hung firmware into a failure; macOS has it as gtimeout (coreutils), if at all.
TIMEOUT := $(shell command -v timeout || command -v gtimeout)
LIMIT   := $(if $(TIMEOUT),$(TIMEOUT) 25)

LIB_SRCS := src/pump.c src/motor.c kit/startup.c
HDRS     := $(wildcard include/*.h kit/*.h) kit/stm32f4_qemu.ld

.PHONY: all run test gdb-server gdb-test clean
all: $(BUILD)/pump.elf

$(BUILD)/pump.elf: $(LIB_SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LIB_SRCS) src/main.c $(LDFLAGS) -Wl,-Map=$(BUILD)/pump.map -lgcc -o $@

$(BUILD)/test.elf: $(LIB_SRCS) tests/test_pump.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LIB_SRCS) tests/test_pump.c $(LDFLAGS) -Wl,-Map=$(BUILD)/test.map -lgcc -o $@

run: $(BUILD)/pump.elf
	$(LIMIT) $(QEMU) $(QEMU_FLAGS) -kernel $<

test: $(BUILD)/test.elf
	$(LIMIT) $(QEMU) $(QEMU_FLAGS) -kernel $<

gdb-server: $(BUILD)/pump.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< -S -gdb tcp::3333

gdb-test: $(BUILD)/test.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< -S -gdb tcp::3333

clean:
	rm -rf $(BUILD)
