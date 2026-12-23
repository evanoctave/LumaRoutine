# hubd - sensor hub daemon, start-up and configuration part (host program)
#
#   make            build build/hubd
#   make run        start-up check with the configuration shipped for fresh installs
#                   (reproduces the reported symptom)
#   make run-ok     start-up check with a configuration written by the old installer (works)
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

SRCS := src/endpoint.c src/config.c
HDRS := $(wildcard include/*.h)

.PHONY: all run run-ok test clean
all: $(BUILD)/hubd

$(BUILD)/hubd: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_config: $(SRCS) tests/test_config.c tests/harness.h $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_config.c -o $@

run: $(BUILD)/hubd
	$(BUILD)/hubd --check conf/minimal.conf

run-ok: $(BUILD)/hubd
	$(BUILD)/hubd --check conf/site-lab3.conf

test: $(BUILD)/test_config
	$(BUILD)/test_config

clean:
	rm -rf build build-san
