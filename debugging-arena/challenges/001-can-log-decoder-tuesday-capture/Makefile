# candecode - decoder for candump logs of the drive test bench (host tool)
#
#   make            build build/candecode
#   make run        decode Tuesday's capture from rig B (reproduces the reported symptom)
#   make run-ok     decode an older capture from rig A (works)
#   make test       build and run the tests (exit status 0 only when they all pass)
#   make SAN=1 ...  the same targets, built with AddressSanitizer + UBSan into build-san/
#   make clean
#
# WERROR= (empty) turns -Werror off if a newer compiler invents a warning.
CC       ?= cc
CFLAGS   ?= -O0 -g
CSTD     := -std=c11
WERROR   ?= -Werror
WARN     := -Wall -Wextra -Wpedantic $(WERROR)
CPPFLAGS := -Iinclude

ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
BUILD    := build-san
else
SANFLAGS :=
BUILD    := build
endif

SRCS := src/candump.c src/msgdb.c src/decode.c
HDRS := $(wildcard include/*.h)

.PHONY: all run run-ok test clean
all: $(BUILD)/candecode

$(BUILD)/candecode: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_decode: $(SRCS) tests/test_decode.c tests/harness.h $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_decode.c -o $@

run: $(BUILD)/candecode
	$(BUILD)/candecode data/rigB-2026-12-01.log

run-ok: $(BUILD)/candecode
	$(BUILD)/candecode data/rigA-2026-11-24.log

test: $(BUILD)/test_decode
	$(BUILD)/test_decode

clean:
	rm -rf build build-san
