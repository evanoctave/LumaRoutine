# Data logger pipeline: block queue, writer pool, session replay tool, tests.
#
#   make          build build/dlog
#   make run      replay a sampling session and audit what was written
#   make test     exit status 0 only when every block is written exactly once
#   make SAN=1    AddressSanitizer + UBSan        make TSAN=1    ThreadSanitizer
#   make clean
CC       ?= cc
CFLAGS   ?= -O1 -g
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-sanitize-recover=undefined
endif
ifeq ($(TSAN),1)
SANFLAGS := -fsanitize=thread
endif

BUILD   := build
SRCS    := src/blockq.c src/logpipe.c
HDRS    := $(wildcard include/*.h)
COMPILE  = $(CC) -std=c11 $(WARN) $(CFLAGS) $(CPPFLAGS) $(SANFLAGS) -pthread

.PHONY: all run test clean
all: $(BUILD)/dlog

$(BUILD)/dlog: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SRCS) src/main.c -o $@

$(BUILD)/test_logpipe: $(SRCS) tests/test_logpipe.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SRCS) tests/test_logpipe.c -o $@

run: $(BUILD)/dlog
	$(BUILD)/dlog

test: $(BUILD)/test_logpipe
	$(BUILD)/test_logpipe

clean:
	rm -rf $(BUILD)
