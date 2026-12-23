# Firmware build of the chapter's GPIO driver for QEMU (-M netduinoplus2, STM32F405 model).
#   make        cross-compile (arm-none-eabi-gcc)
#   make run    run under QEMU, console on the terminal
#   make test   same, with a timeout; exit status = main()'s return value
#   make clean
# Rules come from the shared kit; read firmware-labs/common/qemu-stm32f4/README.md first.
ROOT   := ../../../../..
TARGET := gpio_regs_demo
SRCS   := main.c cmsis_check.c ../gpio_drv.c
KIT    := $(ROOT)/firmware-labs/common/qemu-stm32f4
# -isystem: the vendor headers are not ours to make -Wpedantic clean.
EXTRA_CFLAGS := -I.. -isystem $(ROOT)/third_party/cmsis/device-stm32f4 -isystem $(ROOT)/third_party/cmsis/core
include $(KIT)/qemu.mk
