# Debugging Arena 024 - telemetry gateway
#
#   make            build the demo and the tests
#   make run        simulate a cellular outage on the bench (reproduces the report)
#   make test       run the test suite (exit status 0 only when the defect is fixed)
#   make SAN=1 ...  same targets, built with AddressSanitizer/UBSan and the C library heap
#   make clean

CC      ?= cc
BUILD   ?= build
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
CFLAGS  ?= -O1 -g
CPPFLAGS := -Iinclude -Ikit

ifeq ($(SAN),1)
BUILD   := build-san
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
CPPFLAGS += -DMEM_PASSTHROUGH
endif

LIB_SRCS := src/msg.c src/msgq.c src/uplink.c src/gateway.c kit/mem.c
HEADERS  := $(wildcard include/*.h kit/*.h)

.PHONY: all run test clean
all: $(BUILD)/gwsim $(BUILD)/test_gateway

$(BUILD)/gwsim: src/gwsim.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) src/gwsim.c $(LIB_SRCS) -o $@

$(BUILD)/test_gateway: tests/test_gateway.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) tests/test_gateway.c $(LIB_SRCS) -o $@

run: $(BUILD)/gwsim
	./$(BUILD)/gwsim

test: $(BUILD)/test_gateway
	./$(BUILD)/test_gateway

clean:
	rm -rf build build-san
