# tb-4-04-gpio examples (host). Targets:
#   make            build everything in build/
#   make run        run the two demos (bsrr_vs_odr, bounce_demo)
#   make test       run the unit tests (exit status != 0 on failure)
#   make qemu-test  cross-compile qemu/ and run it under QEMU (needs arm-none-eabi-gcc, qemu-system-arm)
#   make disasm-rmw Thumb-2 instructions of `ODR |= bit` versus `BSRR = bit` (needs arm-none-eabi-gcc)
#   make clean
# Options: CC=clang   SAN=1 (AddressSanitizer + UndefinedBehaviorSanitizer)

CC      ?= cc
UTEST   := ../../../../reusable-libraries/c/test-framework
BUILD   := build
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O1 -g \
           -I. -I$(UTEST)
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
LDFLAGS += -fsanitize=address,undefined
endif

DEMOS := $(BUILD)/bsrr_vs_odr $(BUILD)/bounce_demo
TESTS := $(BUILD)/test_gpio_drv $(BUILD)/test_debounce
HDRS  := $(wildcard *.h) $(UTEST)/utest.h

.PHONY: all run test qemu-test disasm-rmw clean
all: $(DEMOS) $(TESTS)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/bsrr_vs_odr: bsrr_vs_odr.c gpio_fake.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) bsrr_vs_odr.c gpio_fake.c $(LDFLAGS) -o $@

$(BUILD)/bounce_demo: bounce_demo.c debounce.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) bounce_demo.c debounce.c $(LDFLAGS) -o $@

$(BUILD)/test_gpio_drv: test_gpio_drv.c gpio_drv.c gpio_fake.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) test_gpio_drv.c gpio_drv.c gpio_fake.c $(LDFLAGS) -o $@

$(BUILD)/test_debounce: test_debounce.c debounce.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) test_debounce.c debounce.c $(LDFLAGS) -o $@

run: $(DEMOS)
	$(BUILD)/bsrr_vs_odr
	@echo
	$(BUILD)/bounce_demo

test: $(TESTS)
	$(BUILD)/test_gpio_drv
	$(BUILD)/test_debounce

qemu-test:
	$(MAKE) -C qemu test

disasm-rmw: | $(BUILD)
	arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -O1 -ffreestanding -Wall -Wextra -Wpedantic -Werror \
	    -I. -c qemu/rmw_disasm.c -o $(BUILD)/rmw_disasm.o
	arm-none-eabi-objdump -d $(BUILD)/rmw_disasm.o

clean:
	rm -rf $(BUILD)
	$(MAKE) -C qemu clean
