# gpsbridge - host build of the tracker's GPS bridge
#
#   make            build build/gpsbridge
#   make run        replay the parking-garage capture (reproduces the reported symptom)
#   make run-ok     replay the bench capture (works)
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

SRCS := src/nmea.c src/bridge.c
HDRS := $(wildcard include/*.h)

.PHONY: all run run-ok test clean
all: $(BUILD)/gpsbridge

$(BUILD)/gpsbridge: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_bridge: $(SRCS) tests/test_bridge.c tests/harness.h $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_bridge.c -o $@

run: $(BUILD)/gpsbridge
	$(BUILD)/gpsbridge data/garage-2026-12-08.nmea

run-ok: $(BUILD)/gpsbridge
	$(BUILD)/gpsbridge data/bench-window-2026-12-07.nmea

test: $(BUILD)/test_bridge
	$(BUILD)/test_bridge

clean:
	rm -rf build build-san
