# Servo drive trace recorder -- host build of the recorder and its tests.
#
#   make            build everything into build/
#   make run        replay the commissioning session from the support ticket (shows the symptom)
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
LIB   := src/trace.c kit/memtrack.c
HDRS  := $(wildcard include/*.h kit/*.h tests/*.h)

.PHONY: all run test clean

all: $(BUILD)/test_trace $(BUILD)/scope_session

$(BUILD)/test_trace: tests/test_trace.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Itests -o $@ tests/test_trace.c $(LIB) $(LDFLAGS)

$(BUILD)/scope_session: tools/scope_session.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tools/scope_session.c $(LIB) $(LDFLAGS)

run: $(BUILD)/scope_session
	$(BUILD)/scope_session

test: $(BUILD)/test_trace
	$(BUILD)/test_trace

clean:
	rm -rf $(BUILD)
