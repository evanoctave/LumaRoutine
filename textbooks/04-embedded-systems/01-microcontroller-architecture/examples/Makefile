# Chapter 4.01 examples.
#
#   make            build the host tools and (if the Arm toolchain is installed) the firmware
#   make run        run everything: address decoder, clock arithmetic, coreid under QEMU
#   make test       unit tests + cross-check against the vendored CMSIS headers + QEMU self-check
#   make clean
#   make CC=clang   use another host compiler          make SAN=1   AddressSanitizer + UBSan
#
# Host parts need only a C11 compiler (Linux or macOS). The firmware part needs
# arm-none-eabi-gcc and qemu-system-arm; if either is missing it is skipped with a message.

CC      ?= cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
REPO    := ../../../..
UTEST   := $(REPO)/reusable-libraries/c/test-framework
CMSIS   := $(REPO)/third_party/cmsis
BUILD   := build
CROSS   ?= arm-none-eabi-

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
endif

HOST_BINS := $(BUILD)/addr2region $(BUILD)/clock_effects $(BUILD)/test_memmap
HAVE_ARM  := $(shell command -v $(CROSS)gcc 2>/dev/null)
HAVE_QEMU := $(shell command -v qemu-system-arm 2>/dev/null)

# Addresses used by `make run`; the README explains each one.
SAMPLE := 0x00000004 0x08000000 0x2001FFFC 0x20020000 0x40004408 0x40020014 0x40023830 \
          0x40002400 0xE000ED00 0x1FFF7A10

.PHONY: all host firmware run run-host run-firmware test test-host test-firmware clean
all: host firmware

host: $(HOST_BINS)

$(BUILD):
	@mkdir -p $@

$(BUILD)/addr2region: addr2region.c memmap.c memmap.h | $(BUILD)
	$(CC) $(CFLAGS) addr2region.c memmap.c -o $@

$(BUILD)/clock_effects: clock_effects.c | $(BUILD)
	$(CC) $(CFLAGS) clock_effects.c -o $@

$(BUILD)/test_memmap: test_memmap.c memmap.c memmap.h $(UTEST)/utest.h | $(BUILD)
	$(CC) $(CFLAGS) -I$(UTEST) test_memmap.c memmap.c -o $@

# The sub-make must not inherit a host CC given on the command line (make CC=clang).
firmware:
ifneq ($(HAVE_ARM),)
	$(MAKE) -C coreid CC=$(CROSS)gcc all
else
	@echo "skip: $(CROSS)gcc not found - coreid firmware not built"
endif

run: run-host run-firmware

run-host: host
	$(BUILD)/addr2region $(SAMPLE)
	$(BUILD)/clock_effects

run-firmware: firmware
ifneq ($(and $(HAVE_ARM),$(HAVE_QEMU)),)
	$(MAKE) -C coreid CC=$(CROSS)gcc test
else
	@echo "skip: Arm toolchain or qemu-system-arm not found - coreid not run"
endif

test: test-host test-firmware

test-host: host
	$(BUILD)/test_memmap
	$(BUILD)/addr2region --dump | python3 tools/verify_against_cmsis.py \
	    $(CMSIS)/device-stm32f4/stm32f446xx.h $(CMSIS)/core/core_cm4.h

test-firmware: run-firmware

clean:
	rm -rf $(BUILD)
	$(MAKE) -C coreid CC=$(CROSS)gcc clean
