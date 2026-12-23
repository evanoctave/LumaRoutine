# Lab: linker script + startup for a different chip (LM3S6965 on QEMU lm3s6965evb).
#
#   make              build build/lab.elf (+ .map)
#   make test         the self-check: FAILS on the starter, must PASS on your solution
#   make run          run the image under QEMU without the other checks
#   make inspect      section headers, program headers, symbols of interest
#   make gdb-server   QEMU halted at reset, waiting for GDB on tcp::3333
#   make clean
#
# You edit ONLY lab.ld and startup.c. IMPL selects the directory holding those two files, which
# is how the reference solution is run through this same Makefile.

CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
OBJDUMP := $(CROSS)objdump
READELF := $(CROSS)readelf
NM      := $(CROSS)nm
QEMU    ?= qemu-system-arm
PYTHON  ?= python3
IMPL    ?= .
BUILD   ?= build
KIT     := ../../../../firmware-labs/common/qemu-stm32f4
IMGCHK  := ../examples/04-image-check

FLASH_BASE := 0x00000000
FLASH_SIZE := 0x00040000
RAM_BASE   := 0x20000000
RAM_SIZE   := 0x00010000

# The LM3S6965 is a Cortex-M3: no FPU, no DSP extension. Code built for cortex-m4 with hard
# float would contain instructions this core does not have.
ARCH    := -mcpu=cortex-m3 -mthumb
# -fno-delete-null-pointer-checks: on this chip address 0 is a perfectly valid flash address
# (the vector table), so the compiler must not treat "pointer == 0" as impossible.
CFLAGS  := $(ARCH) -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections \
           -fno-delete-null-pointer-checks -Wall -Wextra -Wpedantic -Werror -I. -I$(KIT)
LDFLAGS := $(ARCH) -nostdlib -T $(IMPL)/lab.ld -Wl,--gc-sections
SRCS    := test_main.c $(IMPL)/startup.c
DEPS    := $(SRCS) $(IMPL)/lab.ld lab.h Makefile

QEMU_FLAGS := -M lm3s6965evb -display none -monitor none -serial null \
              -semihosting-config enable=on,target=native

# Leaves 936 bytes minus the test's other variables between .bss and the top of RAM: it still
# FITS in RAM, but less than the required 1 KiB stack reserve remains.
HOG_BYTES := 64600

.PHONY: all test run inspect gdb-server clean \
        check-static check-vectors check-run check-stack-guard
.NOTPARALLEL:

all: $(BUILD)/lab.elf

$(BUILD)/lab.elf: $(DEPS)
	@mkdir -p $(BUILD)
	$(XCC) $(CFLAGS) $(SRCS) $(LDFLAGS) -Wl,-Map=$(BUILD)/lab.map -o $@
	@echo "built $@"

$(BUILD)/lab.bin: $(BUILD)/lab.elf
	@$(OBJCOPY) -O binary $< $@

$(BUILD)/imgcheck:
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(IMGCHK) BUILD=$(abspath $(BUILD))/imgcheck-build >/dev/null
	@cp $(BUILD)/imgcheck-build/imgcheck $@

test: check-static check-vectors check-run check-stack-guard
	@echo "ALL CHECKS PASSED"

# 1. Nothing in the ELF may need loading anywhere but flash.
check-static: $(BUILD)/lab.elf
	@echo "== 1/4 static: load addresses =="
	@$(PYTHON) tools/check_elf.py $(BUILD)/lab.elf $(FLASH_BASE) $(FLASH_SIZE)

# 2. The raw binary must start with a plausible vector table for THIS chip.
check-vectors: check-static $(BUILD)/lab.bin $(BUILD)/imgcheck
	@echo "== 2/4 vector table of the raw binary =="
	@$(BUILD)/imgcheck $(BUILD)/lab.bin $(FLASH_BASE) $(FLASH_SIZE) $(RAM_BASE) $(RAM_SIZE)

# 3. Boot the raw binary - what a programmer would put in flash - and let test_main.c judge.
#    QEMU's output goes to a log first so that a runaway image cannot flood the terminal.
check-run: check-vectors
	@echo "== 3/4 run under QEMU (lm3s6965evb) =="
	@timeout 15 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/lab.bin > $(BUILD)/run.log 2>&1; st=$$?; \
	    grep -v "Timer with period zero" $(BUILD)/run.log | head -n 40; \
	    if [ $$st -eq 124 ]; then echo "FAIL: no result within 15 s (hang, lockup or reset loop)"; fi; \
	    exit $$st

# 4. With a .bss so large that less than 1 KiB is left for the stack, the LINK must fail.
check-stack-guard: check-run
	@echo "== 4/4 stack guard: a link that leaves < 1 KiB of stack must fail =="
	@if $(XCC) $(CFLAGS) -DHOG_BYTES=$(HOG_BYTES) $(SRCS) $(LDFLAGS) -o $(BUILD)/hog.elf \
	        > $(BUILD)/hog.log 2>&1; then \
	    echo "FAIL: the link succeeded although .bss leaves less than 1 KiB for the stack"; exit 1; \
	else \
	    head -n 2 $(BUILD)/hog.log | sed 's/^.*ld: /ld: /'; \
	    echo "ok: link refused"; \
	fi

run: $(BUILD)/lab.bin
	$(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/lab.bin

inspect: $(BUILD)/lab.elf
	$(OBJDUMP) -h -w $(BUILD)/lab.elf | grep -v "\.debug\|\.ARM\.attr\|\.comment"
	$(READELF) -lW $(BUILD)/lab.elf
	$(NM) -n $(BUILD)/lab.elf | grep -E " _(estack|sidata|sdata|edata|sbss|ebss)$$| (g_vectors|Reset_Handler|Default_Handler|t_keep)$$"

gdb-server: $(BUILD)/lab.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/lab.elf -S -gdb tcp::3333

clean:
	rm -rf $(BUILD)
