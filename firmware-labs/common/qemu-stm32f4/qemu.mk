# Shared build rules for bare-metal STM32F4 examples that run under QEMU.
# Include from a Makefile that sets:
#   TARGET  = name of the image (without extension)
#   SRCS    = your C sources
#   KIT     = path to this directory (firmware-labs/common/qemu-stm32f4)
# Optional: OPT (default -O1), EXTRA_CFLAGS, QEMU_MACHINE (default netduinoplus2), QEMU_TIMEOUT (s)
#
# Targets: all (build .elf + .map), run (interactive), test (exit status = main()'s return value),
#          size, disasm, gdb-server (QEMU halted, waiting for gdb on :3333), clean

CROSS        ?= arm-none-eabi-
CC           := $(CROSS)gcc
OBJDUMP      := $(CROSS)objdump
SIZE         := $(CROSS)size
OPT          ?= -O1
QEMU         ?= qemu-system-arm
QEMU_MACHINE ?= netduinoplus2
QEMU_TIMEOUT ?= 20
BUILD        ?= build

CFLAGS  := -mcpu=cortex-m4 -mthumb -std=c11 $(OPT) -g3 -ffreestanding -fno-builtin \
           -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror \
           -I$(KIT) $(EXTRA_CFLAGS)
LDFLAGS := -nostdlib -T $(KIT)/stm32f4_qemu.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map \
           -Wl,--no-warn-rwx-segments
LDLIBS  := -lgcc

# -serial null -serial stdio : serial0 (USART1) discarded, serial1 (USART2 = Nucleo VCP) on the terminal
QEMU_FLAGS := -M $(QEMU_MACHINE) -display none -serial null -serial stdio -monitor none \
              -semihosting-config enable=on,target=native -kernel $(BUILD)/$(TARGET).elf

ALL_SRCS := $(SRCS) $(KIT)/startup.c

.PHONY: all run test size disasm gdb-server clean
all: $(BUILD)/$(TARGET).elf

$(BUILD)/$(TARGET).elf: $(ALL_SRCS) $(KIT)/stm32f4_qemu.ld $(wildcard *.h) $(wildcard $(KIT)/*.h)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ALL_SRCS) $(LDFLAGS) $(LDLIBS) -o $@

run: all
	$(QEMU) $(QEMU_FLAGS)

# `timeout` makes a hung firmware a test failure (status 124) instead of a hung terminal.
test: all
	timeout $(QEMU_TIMEOUT) $(QEMU) $(QEMU_FLAGS)

size: all
	$(SIZE) -A $(BUILD)/$(TARGET).elf

disasm: all
	$(OBJDUMP) -d -S $(BUILD)/$(TARGET).elf | less

gdb-server: all
	$(QEMU) $(QEMU_FLAGS) -S -gdb tcp::3333

clean:
	rm -rf $(BUILD)
