# Extruder controller - bare-metal STM32F405 image, run under QEMU (netduinoplus2).
#   make             build build/extruder.elf (+ .map) and build/test.elf
#   make run         run the firmware with the recorded host session
#   make test        run the test image (exit status 0 = all pass)
#   make gdb-server  start QEMU halted, waiting for a debugger on localhost:3333
#   make clean
CROSS        ?= arm-none-eabi-
CC           := $(CROSS)gcc
QEMU         ?= qemu-system-arm
QEMU_TIMEOUT ?= 20
OPT          ?= -O1
BUILD        := build

CFLAGS  := -mcpu=cortex-m4 -mthumb -std=c11 $(OPT) -g3 -ffreestanding -fno-builtin \
           -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror \
           -Iinclude -Ikit -Idata
LDFLAGS := -nostdlib -T kit/stm32f4_qemu.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments
LDLIBS  := -lgcc

QEMU_FLAGS := -M netduinoplus2 -display none -serial null -serial stdio -monitor none \
              -semihosting-config enable=on,target=native
TIMEOUT := $(shell command -v timeout || command -v gtimeout)
ifneq ($(TIMEOUT),)
TIMEOUT += $(QEMU_TIMEOUT)
endif

LIB  := src/params.c src/heater.c src/protocol.c kit/startup.c
HDRS := $(wildcard include/*.h kit/*.h data/*.h) kit/stm32f4_qemu.ld

.PHONY: all run test gdb-server clean
all: $(BUILD)/extruder.elf $(BUILD)/test.elf

$(BUILD)/extruder.elf: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/main.c $(LIB) $(LDFLAGS) -Wl,-Map=$(BUILD)/extruder.map $(LDLIBS) -o $@

$(BUILD)/test.elf: tests/test_fw.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_fw.c $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

run: $(BUILD)/extruder.elf
	$(TIMEOUT) $(QEMU) $(QEMU_FLAGS) -kernel $<

test: $(BUILD)/test.elf
	$(TIMEOUT) $(QEMU) $(QEMU_FLAGS) -kernel $<

gdb-server: $(BUILD)/extruder.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< -S -gdb tcp:127.0.0.1:3333

clean:
	rm -rf $(BUILD)
