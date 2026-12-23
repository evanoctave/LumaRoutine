# make test                                     build, run the mask rule check and the tests
# make test IMPL=path/to/events.c BUILD=dir     test another implementation
TARGET := events_lab
IMPL   ?= events.c
SRCS    = harness.c $(IMPL)
KIT    := ../../../../firmware-labs/common/qemu-stm32f4
CMSIS  := ../../../../third_party/cmsis
EXTRA_CFLAGS := -I. -DSTM32F446xx -isystem $(CMSIS)/device-stm32f4 -isystem $(CMSIS)/core
# -icount ties emulated time to the instruction count, which makes the run repeatable.
QEMU   := qemu-system-arm -icount shift=4
include $(KIT)/qemu.mk

.PHONY: check-mask
# Requirement R4: the implementation must not mask urgent interrupts.
check-mask: $(IMPL) events.h
	@mkdir -p $(BUILD)
	@$(CC) $(CFLAGS) -c $(IMPL) -o $(BUILD)/impl_check.o
	@if $(OBJDUMP) -d $(BUILD)/impl_check.o | grep -Eiq 'cpsid|msr[[:space:]]+(primask|faultmask)'; \
	 then echo "FAIL rule R4: $(IMPL) sets PRIMASK or FAULTMASK"; exit 1; fi

test: check-mask
