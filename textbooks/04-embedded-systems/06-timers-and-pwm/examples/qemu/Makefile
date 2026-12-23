TARGET := tim2_demo
SRCS   := main.c pwm_servo.c
KIT    := ../../../../../firmware-labs/common/qemu-stm32f4
ifdef TIM_CLK
EXTRA_CFLAGS += -DTIM_CLK_HZ=$(TIM_CLK)u
endif
include $(KIT)/qemu.mk
# Derive virtual time from the instruction count so that runs are repeatable.
QEMU_FLAGS += -icount shift=3

# Expected to FAIL: build with the real board's 16 MHz assumption and run it on QEMU.
wrong-clock:
	rm -rf $(BUILD)
	$(MAKE) test TIM_CLK=16000000; s=$$?; rm -rf $(BUILD); test $$s -ne 0
.PHONY: wrong-clock
