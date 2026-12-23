# Debugging Arena 021 - data logger segment index
#
#   make            build the demo and the tests
#   make run        replay the nightly housekeeping on the bench (reproduces the report)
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

LIB_SRCS := src/segstore.c kit/mem.c
HEADERS  := $(wildcard include/*.h kit/*.h)

.PHONY: all run test clean
all: $(BUILD)/logdemo $(BUILD)/test_segstore

$(BUILD)/logdemo: src/logdemo.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) src/logdemo.c $(LIB_SRCS) -o $@

$(BUILD)/test_segstore: tests/test_segstore.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) tests/test_segstore.c $(LIB_SRCS) -o $@

run: $(BUILD)/logdemo
	./$(BUILD)/logdemo

test: $(BUILD)/test_segstore
	./$(BUILD)/test_segstore

clean:
	rm -rf build build-san
