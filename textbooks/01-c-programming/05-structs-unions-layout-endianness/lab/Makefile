# make test          build and run the acceptance tests against this directory
# make test SAN=1    the same under AddressSanitizer + UBSan (make clean first)
CC     ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -g -O1
ifdef SAN
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
IMPL   ?= .
BUILD  ?= build

all: $(BUILD)/evlog_test

# Always relink: IMPL may differ from the previous run.
$(BUILD)/evlog_test: evlog_test.c $(IMPL)/evlog.c $(IMPL)/evlog.h FORCE
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(IMPL) evlog_test.c $(IMPL)/evlog.c -o $@

test: $(BUILD)/evlog_test
	$(BUILD)/evlog_test

clean:
	rm -rf $(BUILD)

FORCE:

.PHONY: all test clean FORCE
