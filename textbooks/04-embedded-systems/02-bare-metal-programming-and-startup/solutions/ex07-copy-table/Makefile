# Solution to exercise 7 (two RAM regions, table-driven startup).
#   make | make run | make test | make inspect | make clean
CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJDUMP := $(CROSS)objdump
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build
ARCH    := -mcpu=cortex-m4 -mthumb
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT)
LDFLAGS := $(ARCH) -nostdlib -T multi.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/multi.map
QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all run test inspect clean
all: $(BUILD)/multi.elf

$(BUILD)/multi.elf: main.c startup.c multi.ld
	@mkdir -p $(BUILD)
	$(XCC) $(CFLAGS) main.c startup.c $(LDFLAGS) -o $@

run: all
	$(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/multi.elf

test: all
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/multi.elf

inspect: all
	$(OBJDUMP) -h -w $(BUILD)/multi.elf | grep -v "\.debug\|\.ARM\.attr"
	$(OBJDUMP) -s -j .init_tables $(BUILD)/multi.elf

clean:
	rm -rf $(BUILD)
