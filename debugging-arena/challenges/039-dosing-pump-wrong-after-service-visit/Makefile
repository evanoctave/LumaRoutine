# dbg-039 - dosing pump controller (bare-metal Cortex-M4, runs under QEMU)
#
#   make             build the application and the test firmware
#   make run         run the application under QEMU (the service port is your terminal)
#   make test        run the test firmware; exit status 0 only when every check passes
#   make size        section sizes of the application
#   make gdb-server  the application, halted, waiting for gdb on tcp::3333
#   make gdb-server ELF=build/test.elf   the same for the test firmware
#   make clean

CC    := arm-none-eabi-gcc
SIZE  := arm-none-eabi-size
QEMU  ?= qemu-system-arm
OPT   ?= -O1
BUILD ?= build
ELF   ?= $(BUILD)/app.elf

CFLAGS  := -mcpu=cortex-m4 -mthumb -std=c11 $(OPT) -g3 -ffreestanding -fno-builtin \
           -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror \
           -Iinclude -Ikit
LDFLAGS = -nostdlib -T linker.ld -Wl,--gc-sections -Wl,-Map=$(@:.elf=.map) -Wl,--no-warn-rwx-segments
LDLIBS  := -lgcc

QEMU_FLAGS = -M netduinoplus2 -display none -serial null -serial stdio -monitor none \
             -semihosting-config enable=on,target=native

# Link order is part of the image: it decides where each module's variables are placed.
MODULES  := src/events.c src/report.c src/pump.c
APP_SRCS := src/main.c src/board.c $(MODULES) kit/startup.c
TST_SRCS := tests/test_main.c $(MODULES) kit/startup.c
DEPS     := linker.ld $(wildcard include/*.h) $(wildcard kit/*.h)

.PHONY: all run test size gdb-server clean
all: $(BUILD)/app.elf $(BUILD)/test.elf

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/app.elf: $(APP_SRCS) $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(APP_SRCS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD)/test.elf: $(TST_SRCS) $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(TST_SRCS) $(LDFLAGS) $(LDLIBS) -o $@

run: $(BUILD)/app.elf
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $<

test: $(BUILD)/test.elf
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $<

size: $(BUILD)/app.elf
	$(SIZE) -A $<

gdb-server: $(ELF)
	$(QEMU) $(QEMU_FLAGS) -kernel $< -S -gdb tcp::3333

clean:
	rm -rf $(BUILD)
