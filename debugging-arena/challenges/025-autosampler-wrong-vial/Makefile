# Debugging Arena 025 - autosampler motion control (bare-metal Cortex-M4, run under QEMU)
#
#   make             build the bench firmware and the test firmware
#   make run         run the measuring sequence in QEMU (reproduces the report)
#   make test        run the target tests (exit status 0 only when the defect is fixed)
#   make gdb-server  bench firmware halted, waiting for gdb on port $(GDB_PORT)
#   make clean

CC       := arm-none-eabi-gcc
QEMU     ?= qemu-system-arm
BUILD    ?= build
OPT      ?= -O1
GDB_PORT ?= 3333
# `timeout` turns a hung firmware into a failed test; macOS calls it gtimeout (coreutils).
TIMEOUT  := $(shell command -v timeout || command -v gtimeout)
LIMIT     = $(if $(TIMEOUT),$(TIMEOUT) 25)

CFLAGS  := -mcpu=cortex-m4 -mthumb -std=c11 $(OPT) -g3 -ffreestanding -fno-builtin \
           -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -Iinclude -Ikit
LDFLAGS := -nostdlib -T kit/stm32f4_qemu.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments

COMMON  := src/motion.c src/soft_timer.c kit/block_pool.c kit/startup.c kit/libc_min.c
HEADERS := $(wildcard include/*.h kit/*.h) kit/stm32f4_qemu.ld

QEMU_FLAGS = -M netduinoplus2 -display none -serial null -serial stdio -monitor none \
             -semihosting-config enable=on,target=native -kernel

.PHONY: all run test gdb-server clean
all: $(BUILD)/demo.elf $(BUILD)/test.elf

$(BUILD)/demo.elf: src/demo.c $(COMMON) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/demo.c $(COMMON) $(LDFLAGS) -Wl,-Map=$(BUILD)/demo.map -lgcc -o $@

$(BUILD)/test.elf: tests/test_motion.c $(COMMON) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_motion.c $(COMMON) $(LDFLAGS) -Wl,-Map=$(BUILD)/test.map -lgcc -o $@

run: $(BUILD)/demo.elf
	$(LIMIT) $(QEMU) $(QEMU_FLAGS) $<

test: $(BUILD)/test.elf
	$(LIMIT) $(QEMU) $(QEMU_FLAGS) $<

gdb-server: $(BUILD)/demo.elf
	$(QEMU) $(QEMU_FLAGS) $< -S -gdb tcp:127.0.0.1:$(GDB_PORT)

clean:
	rm -rf build
