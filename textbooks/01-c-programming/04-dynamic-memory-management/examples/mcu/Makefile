# Heap-versus-stack demo for a Cortex-M3 under QEMU (machine lm3s6965evb, 64 KiB RAM).
#   make                build both firmware images
#   make run            _sbrk with a stack-limit check: malloc eventually returns NULL
#   make run-unchecked  naive _sbrk: the heap break walks past the stack pointer
#   make clean
# Needs arm-none-eabi-gcc (with newlib-nano) and qemu-system-arm. Not hardware-tested.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
QEMU    ?= qemu-system-arm
BUILD   := build

CFLAGS  := -std=c11 -mcpu=cortex-m3 -mthumb -Os -g -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror
LDFLAGS  = -T lm3s6965.ld -nostartfiles --specs=nano.specs -Wl,--gc-sections \
           -Wl,-Map=$(@:.elf=.map)
SRCS    := main.c sbrk.c startup.c
QFLAGS  := -M lm3s6965evb -nographic -semihosting-config enable=on,target=native -kernel

HAVE_TOOLS := $(and $(shell command -v $(CC) 2>/dev/null),$(shell command -v $(QEMU) 2>/dev/null))

.PHONY: all run run-unchecked test clean

ifeq ($(HAVE_TOOLS),)
all run run-unchecked test:
	@echo "skipped: $(CC) and/or $(QEMU) not found (this demo needs both)"
else
all: $(BUILD)/checked.elf $(BUILD)/unchecked.elf

$(BUILD)/checked.elf: $(SRCS) semihost.h lm3s6965.ld
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SRCS) $(LDFLAGS) -o $@

$(BUILD)/unchecked.elf: $(SRCS) semihost.h lm3s6965.ld
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DUNCHECKED_SBRK $(SRCS) $(LDFLAGS) -o $@

run: $(BUILD)/checked.elf
	$(QEMU) $(QFLAGS) $<

run-unchecked: $(BUILD)/unchecked.elf
	$(QEMU) $(QFLAGS) $<

# The checked build must end with malloc reporting failure, the unchecked one with a
# collision. QEMU prints semihosting console output on stderr, hence 2>&1.
test: all
	@$(QEMU) $(QFLAGS) $(BUILD)/checked.elf 2>&1 | grep -c "malloc reported failure" >/dev/null \
	    && echo "ok: checked _sbrk makes malloc return NULL"
	@$(QEMU) $(QFLAGS) $(BUILD)/unchecked.elf 2>&1 | grep -c "COLLISION" >/dev/null \
	    && echo "ok: unchecked _sbrk lets the heap pass the stack pointer"
endif

clean:
	rm -rf $(BUILD)
