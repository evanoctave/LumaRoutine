# Host examples for tb-1-05. Works with gcc or clang on Linux and macOS.
#   make            build everything into build/
#   make run        run every demo
#   make test       run the record codec tests (exit != 0 on failure)
#   make SAN=1 ...  build with AddressSanitizer + UBSan (run "make clean" first)
# Extra, deliberately broken or cross-target:
#   make bug-ub       misaligned struct-pointer cast (undefined behaviour, expected report)
#   make warn-packed  show the compiler warning for &packed.member
#   make arm-check    compile-time layout checks for 32-bit Arm (needs arm-none-eabi-gcc)
#   make qemu         unaligned loads on Cortex-M0 and M3 (needs qemu-system-arm too)
CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O1
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
ifdef SAN
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BUILD   := build
BINS    := $(addprefix $(BUILD)/,layout packed bitfields unions features endian \
             opaque_demo record_demo record_test cast_bug)

all: $(BINS)

$(BUILD):
	mkdir -p $@

$(BUILD)/%: %.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) -o $@

$(BUILD)/endian: wire.h
$(BUILD)/opaque_demo: movavg.c movavg.h
$(BUILD)/record_demo: record.c record.h wire.h
$(BUILD)/record_test: record.c record.h wire.h
$(BUILD)/cast_bug: record.c record.h wire.h

run: all
	@for b in $(BINS); do echo "== $$b"; ./$$b || exit 1; done

test: $(BUILD)/record_test
	./$(BUILD)/record_test

# Intentionally undefined behaviour: kept out of "all".
bug-ub: bug_misaligned.c | $(BUILD)
	$(CC) -std=c11 -g -O0 -fsanitize=undefined -fno-sanitize-recover=all $< -o $(BUILD)/bug_misaligned
	-./$(BUILD)/bug_misaligned

# Intentionally warns: compiled without -Werror so that you can read the message.
warn-packed: bug_packed_addr.c | $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -c $< -o $(BUILD)/bug_packed_addr.o

ARM_CC     ?= arm-none-eabi-gcc
ARM_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -ffreestanding -mthumb

arm-check: abi_check.c | $(BUILD)
	$(ARM_CC) $(ARM_CFLAGS) -mcpu=cortex-m4 -c $< -o $(BUILD)/abi_check.o
	@echo "32-bit Arm layout assertions hold"

QEMU_LD := -nostdlib -Wl,--build-id=none -T qemu/link.ld

$(BUILD)/m0.elf: qemu/unaligned.c qemu/link.ld | $(BUILD)
	$(ARM_CC) $(ARM_CFLAGS) -O1 -mcpu=cortex-m0 $(QEMU_LD) $< -o $@
$(BUILD)/m3.elf: qemu/unaligned.c qemu/link.ld | $(BUILD)
	$(ARM_CC) $(ARM_CFLAGS) -O1 -mcpu=cortex-m3 $(QEMU_LD) $< -o $@

QEMU_RUN := timeout 10 qemu-system-arm -nographic -semihosting-config enable=on,target=native -monitor none -serial none

qemu: $(BUILD)/m0.elf $(BUILD)/m3.elf
	@echo "== Cortex-M0 (-M microbit)"
	$(QEMU_RUN) -M microbit -kernel $(BUILD)/m0.elf
	@echo "== Cortex-M3 (-M mps2-an385)"
	$(QEMU_RUN) -M mps2-an385 -kernel $(BUILD)/m3.elf

clean:
	rm -rf $(BUILD)

.PHONY: all run test bug-ub warn-packed arm-check qemu clean
