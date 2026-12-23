# Compiled solutions for the tb-4-04-gpio exercises (host).
#   make          build      make run    run ex03 (the predict-the-output listing)
#   make test     run the self-checking solutions (ex08, ex09, ex11)
#   make clean    options: CC=clang  SAN=1
# The lab's reference solution has its own Makefile in lab/.

CC      ?= cc
EX      := ../examples
UTEST   := ../../../../reusable-libraries/c/test-framework
BUILD   := build
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O1 -g \
           -I$(EX) -I$(UTEST)
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
LDFLAGS += -fsanitize=address,undefined
endif

BINS := $(BUILD)/ex03_predict $(BUILD)/ex08_port_write $(BUILD)/ex09_history_debounce $(BUILD)/ex11_lckr_lock
DEPS := $(wildcard $(EX)/*.h) $(UTEST)/utest.h

.PHONY: all run test clean
all: $(BINS)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/ex03_predict: ex03_predict.c $(EX)/gpio_fake.c $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) ex03_predict.c $(EX)/gpio_fake.c $(LDFLAGS) -o $@

$(BUILD)/ex08_port_write: ex08_port_write.c $(EX)/gpio_fake.c $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) ex08_port_write.c $(EX)/gpio_fake.c $(LDFLAGS) -o $@

$(BUILD)/ex09_history_debounce: ex09_history_debounce.c $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) ex09_history_debounce.c $(LDFLAGS) -o $@

$(BUILD)/ex11_lckr_lock: ex11_lckr_lock.c $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) ex11_lckr_lock.c $(LDFLAGS) -o $@

run: $(BUILD)/ex03_predict
	$(BUILD)/ex03_predict

test: all
	$(BUILD)/ex08_port_write
	$(BUILD)/ex09_history_debounce
	$(BUILD)/ex11_lckr_lock

clean:
	rm -rf $(BUILD)
