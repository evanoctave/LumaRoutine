# coreid - bare-metal Cortex-M4 identification program, run under QEMU (netduinoplus2).
# Uses the shared kit in firmware-labs/common/qemu-stm32f4 in place (linker script, startup,
# polling USART2 console, semihosting exit).
#
#   make          build build/coreid.elf
#   make run      run under QEMU, USART2 on the terminal
#   make test     same, with a timeout; exit status = main()'s return value
#   make board    build build-board/coreid.elf for a real NUCLEO-F446RE (compiled only)
#   make clean
TARGET := coreid
SRCS   := main.c
KIT    := ../../../../../firmware-labs/common/qemu-stm32f4
include $(KIT)/qemu.mk

.PHONY: board
board:
	$(MAKE) BUILD=build-board EXTRA_CFLAGS="-DREAL_BOARD -DNO_SEMIHOSTING" all

clean: clean-board
.PHONY: clean-board
clean-board:
	rm -rf build-board
