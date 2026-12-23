# Solution to exercise 11 (a function that executes from RAM).
#   make | make run | make test | make inspect | make clean
CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJDUMP := $(CROSS)objdump
NM      := $(CROSS)nm
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build
ARCH    := -mcpu=cortex-m4 -mthumb
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT)
LDFLAGS := $(ARCH) -nostdlib -T ramfunc.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/ramfunc.map
QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all run test inspect clean
all: $(BUILD)/ramfunc.elf

$(BUILD)/ramfunc.elf: main.c startup.c ramfunc.ld
	@mkdir -p $(BUILD)
	$(XCC) $(CFLAGS) main.c startup.c $(LDFLAGS) -lgcc -o $@

run: all
	$(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/ramfunc.elf

test: all
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/ramfunc.elf

inspect: all
	$(OBJDUMP) -h -w $(BUILD)/ramfunc.elf | grep -v "\.debug\|\.ARM\.attr"
	$(NM) -n $(BUILD)/ramfunc.elf | grep -i "ramfunc\|sum_from_ram\|veneer"
	$(OBJDUMP) -d $(BUILD)/ramfunc.elf | grep -A4 "veneer>:"

clean:
	rm -rf $(BUILD)
