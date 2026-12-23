# Exercise 6 starter: a DELIBERATELY BROKEN linker script and startup file.
# `make test` FAILS here by design; it is not part of the chapter's `make test`.
#
#   make            build build/broken.elf (+ .map)
#   make test       run under QEMU; passes only when all four defects are fixed
#   make inspect    the views you will need: sections, symbols, start of the image
#   make clean
#
# SRC_LD / SRC_STARTUP let the reference solution reuse this Makefile and main.c.

CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJDUMP := $(CROSS)objdump
NM      := $(CROSS)nm
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   ?= build
SRC_LD      ?= broken.ld
SRC_STARTUP ?= broken_startup.c

ARCH    := -mcpu=cortex-m4 -mthumb
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT)
LDFLAGS := $(ARCH) -nostdlib -T $(SRC_LD) -Wl,--gc-sections -Wl,-Map=$(BUILD)/broken.map
QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all test inspect clean
all: $(BUILD)/broken.elf

$(BUILD)/broken.elf: main.c $(SRC_STARTUP) $(SRC_LD)
	@mkdir -p $(BUILD)
	$(XCC) $(CFLAGS) main.c $(SRC_STARTUP) $(LDFLAGS) -o $@

test: all
	@timeout 10 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/broken.elf; st=$$?; \
	    if [ $$st -eq 124 ]; then echo "FAIL: no result within 10 s"; fi; exit $$st

inspect: all
	$(OBJDUMP) -h -w $(BUILD)/broken.elf | grep -v "\.debug\|\.ARM\.attr"
	$(NM) -n $(BUILD)/broken.elf
	$(OBJDUMP) -s --start-address=0x08000000 --stop-address=0x08000040 $(BUILD)/broken.elf

clean:
	rm -rf $(BUILD)
