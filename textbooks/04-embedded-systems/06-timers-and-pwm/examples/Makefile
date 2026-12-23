# Host examples (portable C11) plus the QEMU firmware in qemu/.
CC      ?= cc
CFLAGS  := -std=c11 -g -O1 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
B := build

all: $(B)/test_examples $(B)/timebase_demo $(B)/waveform_demo

$(B):
	mkdir -p $(B)
$(B)/test_examples: test_examples.c timebase.c swtimer.c timer_model.c *.h | $(B)
	$(CC) $(CFLAGS) test_examples.c timebase.c swtimer.c timer_model.c -o $@
$(B)/timebase_demo: timebase_demo.c timebase.c timebase.h | $(B)
	$(CC) $(CFLAGS) timebase_demo.c timebase.c -o $@
$(B)/waveform_demo: waveform_demo.c timer_model.c timer_model.h | $(B)
	$(CC) $(CFLAGS) waveform_demo.c timer_model.c -o $@

run: all
	./$(B)/timebase_demo
	./$(B)/waveform_demo

test: $(B)/test_examples
	./$(B)/test_examples

# Needs arm-none-eabi-gcc and qemu-system-arm.
qemu-run qemu-test:
	$(MAKE) -C qemu test
qemu-wrong-clock:
	$(MAKE) -C qemu wrong-clock

clean:
	rm -rf $(B)
	$(MAKE) -C qemu clean

.PHONY: all run test clean qemu-run qemu-test qemu-wrong-clock
