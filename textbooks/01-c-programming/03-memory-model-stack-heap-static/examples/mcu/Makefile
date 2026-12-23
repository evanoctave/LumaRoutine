# Cortex-M3 memory-model demo for QEMU (-M lm3s6965evb). Needs arm-none-eabi-gcc and
# qemu-system-arm; if either is missing the targets say so and exit 0, so that the host
# examples one directory up are never blocked by a missing cross toolchain.
#
#   make            build demo.elf
#   make run        run it under QEMU (prints to the emulated UART, exits by semihosting)
#   make inspect    size, section headers (VMA vs LMA), symbols, stack usage
#   make clean

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
QEMU    ?= qemu-system-arm

CFLAGS  := -mcpu=cortex-m3 -mthumb -std=c11 -ffreestanding -O1 -g \
           -Wall -Wextra -Wpedantic -Werror \
           -fno-tree-loop-distribute-patterns -fstack-usage
LDFLAGS := -nostdlib -T link.ld -Wl,-Map=demo.map -Wl,--gc-sections

SRCS := startup.c main.c neighbour.c
OBJS := $(SRCS:.c=.o)

HAVE_CC   := $(shell command -v $(CC) 2>/dev/null)
HAVE_QEMU := $(shell command -v $(QEMU) 2>/dev/null)

.PHONY: all run inspect clean

ifeq ($(HAVE_CC),)
all run inspect:
	@echo "SKIP: $(CC) not found; the MCU demo was not built."
else

all: demo.elf

%.o: %.c demo.h
	$(CC) $(CFLAGS) -c -o $@ $<

# neighbour.o is linked last and link.ld places its .bss directly below the stack.
demo.elf: $(OBJS) link.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS)

ifeq ($(HAVE_QEMU),)
run: demo.elf
	@echo "SKIP: $(QEMU) not found; demo.elf was built but not run."
else
run: demo.elf
	$(QEMU) -M lm3s6965evb -nographic -semihosting -kernel demo.elf
endif

inspect: demo.elf
	$(CROSS)size demo.elf
	@echo
	$(CROSS)objdump -h demo.elf | grep -E 'Idx|\.text|\.rodata|\.data|\.bss|\.stack'
	@echo
	$(CROSS)nm -n demo.elf | grep -E ' (_s|_e|g_|k_|main|recurse|Reset_Handler|vector_table)'
	@echo
	cat main.su startup.su

endif

clean:
	rm -f *.o *.su demo.elf demo.map
