# Greenhouse data logger - host build.
#   make            build the logger and the test program
#   make run        run the logger the way the field unit does (killed after 6 s if it never exits)
#   make test       run the tests; exit status 0 only when the defect is fixed
#   make SAN=1 ...  build with AddressSanitizer + UBSan
#   make TSAN=1 ... build with ThreadSanitizer
#   make clean

CC       ?= cc
BUILD    := build
CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS   := -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g
LDFLAGS  :=
LDLIBS   := -pthread

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif
ifeq ($(TSAN),1)
CFLAGS  += -fsanitize=thread -fno-omit-frame-pointer
LDFLAGS += -fsanitize=thread
endif

LIB_SRCS := src/reclog.c src/storage_sim.c
HEADERS  := $(wildcard include/*.h) $(wildcard tests/*.h)

.PHONY: all run test clean
all: $(BUILD)/logger $(BUILD)/test_reclog $(BUILD)/runlimit

$(BUILD)/logger: src/main.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) src/main.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/test_reclog: tests/test_reclog.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/test_reclog.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/runlimit: tools/runlimit.c
	@mkdir -p $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 tools/runlimit.c -o $@

run: $(BUILD)/logger $(BUILD)/runlimit
	$(BUILD)/runlimit 6 $(BUILD)/logger

test: $(BUILD)/test_reclog
	$(BUILD)/test_reclog

clean:
	rm -rf $(BUILD)
