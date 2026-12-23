# Chapter 4.03 examples -- memory-mapped I/O and registers
#
#   make            build the host programs (tests + endianness demo)
#   make run        run the endianness demo, then regprobe under QEMU
#   make test       host tests, then regprobe under QEMU as a self-checking test
#   make host-test  host tests only (no cross toolchain or QEMU needed)
#   make asm        compile asm/bug_missing_volatile.c for Cortex-M4 at -O2 and print the code
#   make ub-demo    build and run the deliberate undefined-behaviour demo under UBSan
#   make clean
#
#   make CC=clang   use another host compiler          make SAN=1   AddressSanitizer + UBSan
#
# Host code is C11 and builds on Linux and macOS. The QEMU part needs arm-none-eabi-gcc and
# qemu-system-arm; when they are missing it is skipped with a message.

CC      ?= cc
ROOT    := ../../../..
CMSIS   := $(ROOT)/third_party/cmsis
UTEST   := $(ROOT)/reusable-libraries/c/test-framework
BUILD   := build

WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS  := -std=c11 -O1 -g $(WARN)
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
endif

# host/ comes first so that stm32f446xx.h finds the host stand-in for core_cm4.h.
HOST_INC := -Ihost -I$(CMSIS)/device-stm32f4 -I$(UTEST) -I.
HDRS     := reg_io.h bitband.h usart_min.h host/fake_bus.h host/core_cm4.h

HAVE_CROSS := $(shell command -v arm-none-eabi-gcc 2>/dev/null)
HAVE_QEMU  := $(shell command -v qemu-system-arm 2>/dev/null)

.PHONY: all run test host-test qemu-run qemu-test asm ub-demo clean
all: $(BUILD)/test_usart_min $(BUILD)/overlay_endian

$(BUILD)/test_usart_min: host/test_usart_min.c host/fake_bus.c usart_min.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DREG_IO_TRACE $(HOST_INC) host/test_usart_min.c host/fake_bus.c usart_min.c -o $@

$(BUILD)/overlay_endian: host/overlay_endian.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) host/overlay_endian.c -o $@

host-test: $(BUILD)/test_usart_min
	./$(BUILD)/test_usart_min

run: all
	./$(BUILD)/overlay_endian
	@$(MAKE) --no-print-directory qemu-run

test: host-test
	@$(MAKE) --no-print-directory qemu-test

qemu-run qemu-test:
ifeq ($(and $(HAVE_CROSS),$(HAVE_QEMU)),)
	@echo "SKIPPED $@: arm-none-eabi-gcc and/or qemu-system-arm not found"
else
	$(MAKE) -C qemu $(patsubst qemu-%,%,$@) CC=arm-none-eabi-gcc
endif

# Compile only: shows what the optimiser does to register accesses that lack `volatile`.
asm:
ifeq ($(HAVE_CROSS),)
	@echo "SKIPPED asm: arm-none-eabi-gcc not found"
else
	@mkdir -p $(BUILD)
	arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -O2 -Wall -Wextra -Wpedantic \
	    -ffreestanding -fno-asynchronous-unwind-tables -S asm/bug_missing_volatile.c \
	    -o $(BUILD)/bug_missing_volatile.s
	@grep -v -E '^[[:space:]]*(@|\.(cpu|arch|fpu|eabi_attribute|file|text|align|p2align|syntax|thumb$$|global|type|size|ident|section))' \
	    $(BUILD)/bug_missing_volatile.s
endif

# Deliberate undefined behaviour (misaligned struct overlay). Always built with UBSan; it is
# expected to print a "runtime error" line. Not part of `make`, `make run` or `make test`.
ub-demo:
	@mkdir -p $(BUILD)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=undefined \
	    host/bug_unaligned_overlay.c -o $(BUILD)/bug_unaligned_overlay
	-./$(BUILD)/bug_unaligned_overlay

clean:
	rm -rf $(BUILD)
	$(MAKE) -C qemu clean
