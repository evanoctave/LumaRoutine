# cure oven controller - Cortex-M4 firmware, runs under QEMU (no board needed)
#
#   make        build build/oven.elf (and build/oven.map)
#   make run    bench run of the first two batches of a shift
#   make test   on-target tests (exit status 0 only when they all pass)
#   make debug  start the bench run halted, waiting for gdb on port $(GDB_PORT)
#   make clean
CROSS    ?= arm-none-eabi-
CC       := $(CROSS)gcc
QEMU     ?= qemu-system-arm
GDB_PORT ?= 3333
# `timeout` is called `gtimeout` on macOS with coreutils; without either, run unguarded.
TIMEOUT  := $(shell command -v timeout || command -v gtimeout)
GUARD    := $(if $(TIMEOUT),$(TIMEOUT) 25)

BUILD  := build
CFLAGS := -mcpu=cortex-m4 -mthumb -std=c11 -O1 -g3 -ffreestanding -fno-builtin \
          -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -Iinclude -Ikit
LDFLAGS = -nostdlib -T kit/stm32f4_qemu.ld -Wl,--gc-sections -Wl,-Map=$(@:.elf=.map) \
          -Wl,--no-warn-rwx-segments

APP   := src/swtimer.c src/heater.c src/preheat.c src/cure.c sim/oven_hw.c kit/startup.c kit/mem.c
HDRS  := $(wildcard include/*.h kit/*.h)

# -icount ties emulated time to the instruction count, so every run is identical.
QEMU_FLAGS := -M netduinoplus2 -display none -serial null -serial stdio -monitor none \
              -semihosting-config enable=on,target=native -icount shift=3,align=off,sleep=off

.PHONY: all run test debug clean
all: $(BUILD)/oven.elf

$(BUILD)/oven.elf: $(APP) src/main.c $(HDRS) kit/stm32f4_qemu.ld
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(APP) src/main.c $(LDFLAGS) -lgcc -o $@

$(BUILD)/test_oven.elf: $(APP) tests/test_oven.c $(HDRS) kit/stm32f4_qemu.ld
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(APP) tests/test_oven.c $(LDFLAGS) -lgcc -o $@

run: $(BUILD)/oven.elf
	$(GUARD) $(QEMU) $(QEMU_FLAGS) -kernel $<

test: $(BUILD)/test_oven.elf
	$(GUARD) $(QEMU) $(QEMU_FLAGS) -kernel $<

debug: $(BUILD)/oven.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< -S -gdb tcp:127.0.0.1:$(GDB_PORT)

clean:
	rm -rf $(BUILD)
