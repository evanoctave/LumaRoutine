# One QEMU image: make -f image.mk TARGET=name SRCS=name.c [test]
KIT   := ../../../../firmware-labs/common/qemu-stm32f4
CMSIS := ../../../../third_party/cmsis
EXTRA_CFLAGS := -DSTM32F446xx -isystem $(CMSIS)/device-stm32f4 -isystem $(CMSIS)/core
include $(KIT)/qemu.mk
