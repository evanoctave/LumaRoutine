# fwagent - PC build of the field-update loader
#
#   make            build build/fwagent (release flags, with debug information)
#   make run        replay the session from the rework bench (reproduces the symptom)
#   make run-ok     replay the session from production station 1 (works)
#   make test       build and run the tests (exit status 0 only when they all pass)
#   make SAN=1 ...  the same targets, built with AddressSanitizer + UBSan into build-san/
#   make clean      removes the builds and any core files in this directory
#
# WERROR= (empty) turns -Werror off if a newer compiler invents a warning.
CC       ?= cc
CFLAGS   ?= -O2 -g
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

SRCS := src/proto.c src/loader.c
HDRS := $(wildcard include/*.h)

.PHONY: all run run-ok test clean
all: $(BUILD)/fwagent

$(BUILD)/fwagent: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_loader: $(SRCS) tests/test_loader.c tests/harness.h $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_loader.c -o $@

run: $(BUILD)/fwagent
	$(BUILD)/fwagent data/rework-2026-12-16.hex

run-ok: $(BUILD)/fwagent
	$(BUILD)/fwagent data/station1-2026-12-15.hex

test: $(BUILD)/test_loader
	$(BUILD)/test_loader

clean:
	rm -rf build build-san core core.*
