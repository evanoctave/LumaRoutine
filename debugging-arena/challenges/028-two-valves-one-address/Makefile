# Valve-bus address server: lease table, commissioning demo, tests.
#
#   make          build build/valved
#   make run      six nodes announce themselves at once
#   make test     exit status 0 only when the lease tests pass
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
SRCS    := src/lease.c
HDRS    := $(wildcard include/*.h)
COMPILE  = $(CC) -std=c11 $(WARN) $(CFLAGS) $(CPPFLAGS) $(SANFLAGS) -pthread

.PHONY: all run test clean
all: $(BUILD)/valved

$(BUILD)/valved: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SRCS) src/main.c -o $@

$(BUILD)/test_lease: $(SRCS) tests/test_lease.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SRCS) tests/test_lease.c -o $@

run: $(BUILD)/valved
	$(BUILD)/valved

test: $(BUILD)/test_lease
	$(BUILD)/test_lease

clean:
	rm -rf $(BUILD)
