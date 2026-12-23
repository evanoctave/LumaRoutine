# Host-side model of Cortex-M reset + sanity checks for a raw firmware image.
# Portable C11: builds with gcc and clang on Linux and macOS.
#
#   make              build build/imgcheck and build/test_image_check
#   make test         run the unit tests (host only; no cross toolchain needed)
#   make run          build ../01-from-scratch and check its .bin (needs arm-none-eabi-gcc)
#   make SAN=1 test   the same under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang     use clang
#   make clean

CC      ?= cc
CFLAGS  ?= -O1 -g
WARN    := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
UTEST   := ../../../../../reusable-libraries/c/test-framework
BUILD   := build
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

.PHONY: all test run clean
all: $(BUILD)/imgcheck $(BUILD)/test_image_check

$(BUILD):
	mkdir -p $@

$(BUILD)/imgcheck: imgcheck.c image_check.c image_check.h | $(BUILD)
	$(CC) $(WARN) $(CFLAGS) $(SANFLAGS) imgcheck.c image_check.c -o $@

$(BUILD)/test_image_check: test_image_check.c image_check.c image_check.h | $(BUILD)
	$(CC) $(WARN) $(CFLAGS) $(SANFLAGS) -I$(UTEST) test_image_check.c image_check.c -o $@

test: all
	$(BUILD)/test_image_check

IMAGE := ../01-from-scratch/build/minimal.bin
run: all
	@if command -v arm-none-eabi-gcc >/dev/null 2>&1; then \
	    $(MAKE) --no-print-directory -C ../01-from-scratch all >/dev/null && \
	    $(BUILD)/imgcheck $(IMAGE); \
	else echo "arm-none-eabi-gcc not found: skipping (run 'make test' for the host-only tests)"; fi

clean:
	rm -rf $(BUILD)
