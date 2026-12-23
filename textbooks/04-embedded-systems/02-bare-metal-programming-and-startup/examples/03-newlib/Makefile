# What a C library costs on bare metal. Same main.c, four builds:
#
#   make VARIANT=bare   no libc (-nostdlib), kit console only
#   make VARIANT=nano   newlib-nano  (--specs=nano.specs) + our syscalls.c      [default]
#   make VARIANT=nanofloat  as nano, plus floating-point printf (-u _printf_float)
#   make VARIANT=full   full newlib                       + our syscalls.c
#
#   make run | make test    run the selected variant under QEMU
#   make sizes              build all four and print a size table
#   make demo-missing-syscalls   link the nano variant WITHOUT syscalls.c (expected to fail)
#   make clean
#
# Needs the newlib packages of the toolchain (libc.a, libc_nano.a, nano.specs). Uses the
# repository kit's startup and linker script.

CROSS   ?= arm-none-eabi-
XCC     := $(CROSS)gcc
SIZE    := $(CROSS)size
QEMU    ?= qemu-system-arm
KIT     := ../../../../../firmware-labs/common/qemu-stm32f4
BUILD   := build
VARIANT ?= nano
OUT     := $(BUILD)/$(VARIANT)

ARCH    := -mcpu=cortex-m4 -mthumb
WARN    := -Wall -Wextra -Wpedantic -Werror
COMMON  := $(ARCH) -std=c11 -Os -g -ffunction-sections -fdata-sections $(WARN) -I$(KIT)
LDBASE  := $(ARCH) -T $(KIT)/stm32f4_qemu.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
           -Wl,-Map=$(OUT)/app.map

ifeq ($(VARIANT),bare)
CFLAGS  := $(COMMON) -ffreestanding
LDFLAGS := $(LDBASE) -nostdlib
SRCS    := main.c
LDLIBS  := -lgcc
else ifeq ($(VARIANT),nano)
# -nostartfiles: use OUR startup.c instead of newlib's crt0.o, but keep the default libraries
# (-lc -lgcc). nano.specs swaps libc.a for libc_nano.a.
CFLAGS  := $(COMMON) -DUSE_LIBC
LDFLAGS := $(LDBASE) -nostartfiles --specs=nano.specs
SRCS    := main.c syscalls.c
LDLIBS  :=
else ifeq ($(VARIANT),nanofloat)
# newlib-nano leaves %f out of printf unless the symbol _printf_float is pulled in.
CFLAGS  := $(COMMON) -DUSE_LIBC -DUSE_FLOAT
LDFLAGS := $(LDBASE) -nostartfiles --specs=nano.specs -u _printf_float
SRCS    := main.c syscalls.c
LDLIBS  :=
else ifeq ($(VARIANT),full)
CFLAGS  := $(COMMON) -DUSE_LIBC
LDFLAGS := $(LDBASE) -nostartfiles
SRCS    := main.c syscalls.c
LDLIBS  :=
else
$(error VARIANT must be bare, nano, nanofloat or full)
endif

QEMU_FLAGS := -M netduinoplus2 -display none -monitor none -serial null -serial stdio \
              -semihosting-config enable=on,target=native

.PHONY: all run test sizes demo-missing-syscalls clean
all: $(OUT)/app.elf

$(OUT)/app.elf: $(SRCS) $(KIT)/startup.c $(KIT)/stm32f4_qemu.ld
	@mkdir -p $(OUT)
	$(XCC) $(CFLAGS) $(SRCS) $(KIT)/startup.c $(LDFLAGS) $(LDLIBS) -o $@

run: all
	$(QEMU) $(QEMU_FLAGS) -kernel $(OUT)/app.elf

test: all
	timeout 20 $(QEMU) $(QEMU_FLAGS) -kernel $(OUT)/app.elf

sizes:
	@for v in bare nano nanofloat full; do \
	    $(MAKE) --no-print-directory VARIANT=$$v all >/dev/null || exit 1; done
	$(SIZE) $(BUILD)/bare/app.elf $(BUILD)/nano/app.elf $(BUILD)/nanofloat/app.elf $(BUILD)/full/app.elf

demo-missing-syscalls:
	@mkdir -p $(BUILD)/nosys
	@echo "--- newlib-nano without syscalls.c (expected to fail) ---"
	@if $(XCC) $(COMMON) -DUSE_LIBC main.c $(KIT)/startup.c $(ARCH) -T $(KIT)/stm32f4_qemu.ld \
	      -Wl,--gc-sections -Wl,--no-warn-rwx-segments -nostartfiles --specs=nano.specs \
	      -o $(BUILD)/nosys/app.elf 2>&1 | grep -E "undefined reference|is not implemented" | \
	      sed -E 's/.*(undefined reference to .*)/\1/; s/.*warning: (.*)/warning: \1/' | sort -u; \
	   test -f $(BUILD)/nosys/app.elf; then echo "unexpected: link succeeded"; exit 1; \
	else echo "--- link failed as expected ---"; fi

clean:
	rm -rf $(BUILD)
