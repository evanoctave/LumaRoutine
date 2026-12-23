# Pump-station gateway uplink - host build.
#   make            build build/gwsim and build/test_uplink
#   make run        simulate three reporting cycles and show what the control room receives
#   make test       run the unit tests (exit status 0 = all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CC      ?= cc
OPT     ?= -O0 -g
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror $(OPT) -Iinclude
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/uplink.c
HDRS  := include/uplink.h

.PHONY: all run test clean
all: $(BUILD)/gwsim $(BUILD)/test_uplink

$(BUILD)/gwsim: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/main.c $(LIB) $(LDFLAGS) -o $@

$(BUILD)/test_uplink: tests/test_uplink.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_uplink.c $(LIB) $(LDFLAGS) -o $@

run: $(BUILD)/gwsim
	$(BUILD)/gwsim

test: $(BUILD)/test_uplink
	$(BUILD)/test_uplink

clean:
	rm -rf $(BUILD)
