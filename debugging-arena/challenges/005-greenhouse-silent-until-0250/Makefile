# greenctl - PC build of the greenhouse controller
#
#   make            build build/greenctl
#   make run        replay last night with the current plan (reproduces the symptom)
#   make run-ok     replay last night with November's plan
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

SRCS := src/registry.c src/plan.c src/control.c
HDRS := $(wildcard include/*.h)

.PHONY: all run run-ok test clean
all: $(BUILD)/greenctl

$(BUILD)/greenctl: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_control: $(SRCS) tests/test_control.c tests/harness.h $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_control.c -o $@

run: $(BUILD)/greenctl
	$(BUILD)/greenctl data/plan.conf data/night-2026-12-18.csv

run-ok: $(BUILD)/greenctl
	$(BUILD)/greenctl data/plan-november.conf data/night-2026-12-18.csv

test: $(BUILD)/test_control
	$(BUILD)/test_control

clean:
	rm -rf build build-san core core.*
