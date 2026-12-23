# What -ffreestanding -nostdlib does NOT remove: compiler-generated calls to memcpy/memset and to
# libgcc, and the FPU's need to be switched on. Uses the repository kit's startup and linker
# script so that this directory contains only the code under discussion.
#
#   make                      build build/freestanding.elf (mini_libc.c + -lgcc), soft float
#   make run | make test      run under QEMU; exit status = number of failed checks
#   make demo-missing-libc    link WITHOUT mini_libc.o  -> expected undefined references
#   make demo-missing-libgcc  link WITHOUT -lgcc        -> expected undefined references
#   make demo-fpu             hard-float build with and without enabling the FPU
#   make calls                show the library calls the compiler generated in work.o
#   make demo-loop-idiom      what a clearing loop becomes with and without -ffreestanding
#   make clean

CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
OBJDUMP := $(CROSS)objdump
NM      := $(CROSS)nm
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build

# FLOAT=soft : no FPU instructions, float arithmetic is done by libgcc routines
# FLOAT=hard : FPU instructions and float arguments passed in FPU registers
FLOAT ?= soft
ifeq ($(FLOAT),hard)
ARCH := -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16
else
ARCH := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
endif
OUT := $(BUILD)/$(FLOAT)

CFLAGS  := $(ARCH) -std=c11 -O2 -g -ffreestanding -ffunction-sections -fdata-sections \
           -Wall -Wextra -Wpedantic -Werror -I$(KIT) $(EXTRA_CFLAGS)
LDFLAGS := $(ARCH) -nostdlib -T $(KIT)/stm32f4_qemu.ld -Wl,--gc-sections \
           -Wl,--no-warn-rwx-segments
QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all run test demo-missing-libc demo-missing-libgcc demo-fpu demo-loop-idiom calls clean
all: $(OUT)/freestanding.elf

$(OUT):
	mkdir -p $@

$(OUT)/startup.o: $(KIT)/startup.c | $(OUT)
	$(XCC) $(CFLAGS) -c $< -o $@

$(OUT)/main.o: main.c work.h | $(OUT)
	$(XCC) $(CFLAGS) -c $< -o $@

$(OUT)/work.o: work.c work.h | $(OUT)
	$(XCC) $(CFLAGS) -c $< -o $@

$(OUT)/mini_libc.o: mini_libc.c | $(OUT)
	$(XCC) $(CFLAGS) -fno-tree-loop-distribute-patterns -c $< -o $@

$(OUT)/freestanding.elf: $(OUT)/startup.o $(OUT)/main.o $(OUT)/work.o $(OUT)/mini_libc.o
	$(XCC) $(LDFLAGS) $^ -lgcc -o $@

run: all
	$(QEMU) $(QEMU_FLAGS) -kernel $(OUT)/freestanding.elf

test: all
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(OUT)/freestanding.elf

# The next two targets SUCCEED when the link FAILS, because failing is the point.
demo-missing-libc: $(OUT)/startup.o $(OUT)/main.o $(OUT)/work.o
	@echo "--- linking without mini_libc.o (expected to fail) ---"
	@if $(XCC) $(LDFLAGS) $^ -lgcc -o $(OUT)/nolibc.elf; then \
	    echo "unexpected: link succeeded"; exit 1; \
	else echo "--- link failed as expected ---"; fi

demo-missing-libgcc: $(OUT)/startup.o $(OUT)/main.o $(OUT)/work.o $(OUT)/mini_libc.o
	@echo "--- linking without -lgcc (expected to fail) ---"
	@if $(XCC) $(LDFLAGS) $^ -o $(OUT)/nolibgcc.elf; then \
	    echo "unexpected: link succeeded"; exit 1; \
	else echo "--- link failed as expected ---"; fi

calls: $(OUT)/work.o
	$(NM) -u $(OUT)/work.o

# -r shows relocations: a line naming memset means "this code calls memset".
demo-loop-idiom: | $(OUT)
	@echo "--- -O2 -ffreestanding ---"
	@$(XCC) $(ARCH) -std=c11 -O2 -ffreestanding -c loop_idiom.c -o $(OUT)/loop_free.o
	@$(OBJDUMP) -dr $(OUT)/loop_free.o | sed -n '/<clear_words>:/,$$p'
	@echo "--- -O2 (hosted, the compiler's default) ---"
	@$(XCC) $(ARCH) -std=c11 -O2 -c loop_idiom.c -o $(OUT)/loop_hosted.o
	@$(OBJDUMP) -dr $(OUT)/loop_hosted.o | sed -n '/<clear_words>:/,$$p'

# Hard float, FPU left disabled: the first FPU instruction raises UsageFault(NOCP), which the
# kit's startup reports through Default_Handler and exit status 70. Then the same code with the
# two CPACR fields set.
demo-fpu:
	$(MAKE) --no-print-directory FLOAT=hard BUILD=$(BUILD)/fpu-off all
	@echo "--- hard float, FPU not enabled (expected: Default_Handler, status 70) ---"
	@timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/fpu-off/hard/freestanding.elf; \
	    st=$$?; echo "exit status $$st"; test $$st -eq 70
	$(MAKE) --no-print-directory FLOAT=hard BUILD=$(BUILD)/fpu-on EXTRA_CFLAGS=-DENABLE_FPU all
	@echo "--- hard float, FPU enabled (expected: PASS, status 0) ---"
	@timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(BUILD)/fpu-on/hard/freestanding.elf
	@echo "--- scale() compiled for soft float ---"
	@$(MAKE) --no-print-directory FLOAT=soft all >/dev/null
	@$(OBJDUMP) -d --disassemble=scale $(BUILD)/soft/freestanding.elf | sed -n '/<scale>:/,$$p'
	@echo "--- scale() compiled for hard float ---"
	@$(OBJDUMP) -d --disassemble=scale $(BUILD)/fpu-on/hard/freestanding.elf | sed -n '/<scale>:/,$$p'

clean:
	rm -rf $(BUILD)
