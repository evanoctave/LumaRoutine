# Worked example: a bare-metal image built from nothing but three files in this directory
# (minimal.ld, startup.c, main.c) plus two small headers from the repository kit.
# Every flag is spelled out here on purpose; read it top to bottom.
#
#   make            build build/minimal.elf, .bin, .hex and .map
#   make run        run the ELF under QEMU (USART2 on your terminal)
#   make test       same, with a timeout; exit status = main()'s return value
#   make run-bin    boot the raw .bin instead of the ELF (what a flash programmer would write)
#   make inspect    size, section headers, program headers, symbols, start of the .bin
#   make disasm     disassembly of the vector table and Reset_Handler
#   make gdb-server QEMU halted at reset, waiting for GDB on tcp::3333
#   make clean

CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
OBJDUMP := $(CROSS)objdump
SIZE    := $(CROSS)size
NM      := $(CROSS)nm
READELF := $(CROSS)readelf
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build
TARGET  := minimal

# -mcpu=cortex-m4   instruction set and tuning: ARMv7E-M
# -mthumb           Thumb-2 encoding (the only one a Cortex-M executes)
# -ffreestanding    no hosted C library is assumed; main() is not special
# -ffunction-sections -fdata-sections   one section per function/object, so that the linker's
#                   --gc-sections can drop what is never referenced
ARCH    := -mcpu=cortex-m4 -mthumb
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT) $(EXTRA_CFLAGS)
# -nostdlib         link neither crt0.o (startup) nor libc/libgcc unless named explicitly
# -T minimal.ld     our linker script replaces the default one completely
LDFLAGS := $(ARCH) -nostdlib -T minimal.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map
LDLIBS  := -lgcc

OBJS := $(BUILD)/startup.o $(BUILD)/main.o

QEMU_COMMON := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
               -semihosting-config enable=on,target=native

.PHONY: all run test run-bin inspect disasm gdb-server clean
all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c | $(BUILD)
	$(XCC) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) minimal.ld
	$(XCC) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@

# The ELF is a container (sections, symbols, debug info). A flash programmer wants only the bytes.
$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD):
	mkdir -p $@

run: all
	$(QEMU) $(QEMU_COMMON) -kernel $(BUILD)/$(TARGET).elf

test: all
	timeout 20 $(QEMU) $(QEMU_COMMON) -kernel $(BUILD)/$(TARGET).elf

# A raw binary carries no addresses. The generic loader device puts it at the flash base, which
# is exactly what `st-flash write minimal.bin 0x08000000` would do on a board.
run-bin: all
	timeout 20 $(QEMU) $(QEMU_COMMON) -device loader,file=$(BUILD)/$(TARGET).bin,addr=0x08000000

inspect: all
	$(SIZE) $(BUILD)/$(TARGET).elf
	$(OBJDUMP) -h $(BUILD)/$(TARGET).elf
	$(READELF) -lW $(BUILD)/$(TARGET).elf
	$(NM) -n $(BUILD)/$(TARGET).elf
	ls -l $(BUILD)/$(TARGET).bin
	od -A x -t x4 -N 32 $(BUILD)/$(TARGET).bin

disasm: all
	$(OBJDUMP) -s -j .isr_vector $(BUILD)/$(TARGET).elf | head -n 8
	$(OBJDUMP) -d --disassemble=Reset_Handler $(BUILD)/$(TARGET).elf

gdb-server: all
	$(QEMU) $(QEMU_COMMON) -kernel $(BUILD)/$(TARGET).elf -S -gdb tcp::3333

clean:
	rm -rf $(BUILD)
