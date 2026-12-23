# broker - session table of the field-bus command broker, incident replay and unit tests (host)
#
#   make            build build/brokersim
#   make run        replay the event sequence of the incident report
#   make test       build and run the unit tests (exit status 0 only when they all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CC       ?= cc
CFLAGS   ?= -O0 -g
CSTD     := -std=c11
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

BUILD := build
SRCS  := src/broker.c
HDRS  := $(wildcard include/*.h)

.PHONY: all run test clean
all: $(BUILD)/brokersim

$(BUILD)/brokersim: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_broker: $(SRCS) tests/test_broker.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_broker.c -o $@

run: $(BUILD)/brokersim
	$(BUILD)/brokersim

test: $(BUILD)/test_broker
	$(BUILD)/test_broker

clean:
	rm -rf $(BUILD)
