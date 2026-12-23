# Host examples for tb-4-07. make | make run | make test | make stm32 | make clean
# make CC=clang and make SAN=1 are supported.
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Werror -O2 -g
LDLIBS = -lm
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif

PROGS = aliasing_demo oversample_demo frontend_demo thermistor_demo test_adc
HDRS = adc_model.h convert.h thermistor.h
LIB = adc_model.c convert.c thermistor.c

all: $(PROGS)

$(PROGS): %: %.c $(LIB) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $< $(LIB) $(LDLIBS)

run: all
	./aliasing_demo
	./oversample_demo
	./frontend_demo
	./thermistor_demo

test: test_adc
	./test_adc

# Compile (not link, not run) the register-level example for the Cortex-M4F.
CMSIS = ../../../../third_party/cmsis
ARMCC ?= arm-none-eabi-gcc
ARMFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -mcpu=cortex-m4 -mthumb \
	-mfloat-abi=hard -mfpu=fpv4-sp-d16 -ffreestanding -DSTM32F446xx \
	-isystem $(CMSIS)/device-stm32f4 -isystem $(CMSIS)/core

stm32: stm32/adc_f446_config.o

stm32/adc_f446_config.o: stm32/adc_f446_config.c
	$(ARMCC) $(ARMFLAGS) -c -o $@ $<

clean:
	rm -f $(PROGS) stm32/*.o
	rm -rf *.dSYM

.PHONY: all run test stm32 clean
