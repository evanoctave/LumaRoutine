# dbg-037 - sensor hub uplink
#
#   make            build hubsim and the test program
#   make run        play the traffic of three sensors through one connection worker
#   make test       run the tests; exit status 0 only when every case passes
#   make SAN=1 ...  the same with AddressSanitizer + UBSan (investigation aid)
#   make clean

CC      ?= cc
OPT     ?= -O1
BUILD   ?= build
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror $(OPT) -g -Iinclude
LDFLAGS :=
LDLIBS  := -pthread

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

OBJS := $(BUILD)/frame.o $(BUILD)/conn.o
HDRS := include/frame.h include/conn.h

.PHONY: all run test clean
all: $(BUILD)/hubsim $(BUILD)/test_uplink

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/hubsim: src/hubsim.c $(OBJS) $(HDRS)
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(OBJS) $(LDLIBS) -o $@

$(BUILD)/test_uplink: tests/test_uplink.c tests/small_stack.h $(OBJS) $(HDRS)
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(OBJS) $(LDLIBS) -o $@

run: $(BUILD)/hubsim
	./$(BUILD)/hubsim

test: $(BUILD)/test_uplink
	./$(BUILD)/test_uplink

clean:
	rm -rf $(BUILD)
