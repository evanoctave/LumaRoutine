# Plant telemetry gateway -- host build of the broker core, a traffic replay and the tests.
#
#   make            build everything into build/
#   make run        replay ten minutes of plant traffic (shows the symptom)
#   make test       run the tests; exit status 0 only when every check passes
#   make SAN=1 ...  same, built with AddressSanitizer + UBSan (investigation aid)
#   make clean

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
OPT     ?= -O0 -g
CFLAGS  := $(CSTD) $(WARN) $(OPT) -Iinclude -Ikit
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/broker.c src/outq.c src/msg.c src/topic.c kit/memtrack.c
HDRS  := $(wildcard include/*.h kit/*.h tests/*.h)

.PHONY: all run test clean

all: $(BUILD)/test_broker $(BUILD)/replay

$(BUILD)/test_broker: tests/test_broker.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Itests -o $@ tests/test_broker.c $(LIB) $(LDFLAGS)

$(BUILD)/replay: tools/replay.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tools/replay.c $(LIB) $(LDFLAGS)

run: $(BUILD)/replay
	$(BUILD)/replay

test: $(BUILD)/test_broker
	$(BUILD)/test_broker

clean:
	rm -rf $(BUILD)
