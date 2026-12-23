# make          build host tests and all firmware images
# make run      build and run everything (firmware under QEMU netduinoplus2)
# make test     same as run; any failing check gives a non-zero exit status
# make host     host tests only; add SAN=1 for ASan/UBSan, CC=clang for clang
CC      ?= cc
CROSS   ?= arm-none-eabi-
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=all
LDFLAGS += -fsanitize=address,undefined
endif

B      := build/host
IMAGES := ticks frame preempt race relatch uart_rx
FW      = $(MAKE) -s --no-print-directory -f image.mk CC=$(CROSS)gcc BUILD=build/fw TARGET=$(1) SRCS=$(2)

.PHONY: all host fw run test test-host test-fw clean
all: host fw

host: $(B)/ring_test $(B)/exti_test

$(B)/ring_test: ring_test.c ring.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -pthread ring_test.c $(LDFLAGS) -o $@

$(B)/exti_test: exti_test.c exti_model.c exti_model.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) exti_test.c exti_model.c $(LDFLAGS) -o $@

fw:
	@set -e; for n in $(IMAGES) exti_button; do $(call FW,$$n,$$n.c) all; done

test-host: host
	./$(B)/ring_test
	./$(B)/exti_test

# The pause matters: QEMU 8.2 discards bytes that arrive before UE and RE are set.
test-fw: fw
	@echo "== ticks";   $(call FW,ticks,ticks.c)     test </dev/null
	@echo "== frame";   $(call FW,frame,frame.c)     test </dev/null
	@echo "== preempt"; $(call FW,preempt,preempt.c) test </dev/null
	@echo "== race";    $(call FW,race,race.c)       test </dev/null
	@echo "== relatch"; (sleep 1; printf 'Z') | $(call FW,relatch,relatch.c) test
	@echo "== uart_rx"; (sleep 1; printf 'motor on\nspeed 40\nstop\n') | $(call FW,uart_rx,uart_rx.c) test

run test: test-host test-fw

clean:
	rm -rf build
