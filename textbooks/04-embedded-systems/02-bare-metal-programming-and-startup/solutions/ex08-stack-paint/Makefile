# Solution to exercise 8 (stack painting and high-water mark).
#   make | make run | make test | make clean
CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build
ARCH    := -mcpu=cortex-m4 -mthumb
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT)
LDFLAGS := $(ARCH) -nostdlib -T paint.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/paint.map
QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all run test clean
all: $(BUILD)/paint.elf

$(BUILD)/paint.elf: main.c startup.c stack_check.h paint.ld
	@mkdir -p $(BUILD)
	$(XCC) $(CFLAGS) main.c startup.c $(LDFLAGS) -o $@

run: all
	$(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/paint.elf

test: all
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/paint.elf

clean:
	rm -rf $(BUILD)
