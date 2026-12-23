# regprobe under QEMU (netduinoplus2 = STM32F405 model), built with the shared bare-metal kit.
#   make        build build/regprobe.elf
#   make run    run it (USART2 on the terminal)
#   make test   run it with a timeout; exit status = number of failed checks
#   make clean
TARGET := regprobe
SRCS   := main.c ../usart_min.c
ROOT   := ../../../../..
KIT    := $(ROOT)/firmware-labs/common/qemu-stm32f4
CMSIS  := $(ROOT)/third_party/cmsis
EXTRA_CFLAGS := -I$(CMSIS)/device-stm32f4 -I$(CMSIS)/core
include $(KIT)/qemu.mk

# Extra prerequisites: rebuild when the shared headers of the example change.
$(BUILD)/$(TARGET).elf: ../reg_io.h ../bitband.h ../usart_min.h

# Show that the access layer costs nothing: the machine code of two small functions.
.PHONY: show-code
show-code: all
	$(OBJDUMP) -d --no-show-raw-insn $(BUILD)/$(TARGET).elf | \
	  awk '/<usart_min_clear_tc>:|<usart_min_set_stop_bits>:/{p=1} p&&/^$$/{p=0} p'
