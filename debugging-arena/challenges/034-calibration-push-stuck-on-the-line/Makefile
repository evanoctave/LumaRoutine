# Calibration push tool - host build.
#   make            build the tool and the test program
#   make run        push a batch of 3000 simulated modules (killed after 9 s if it never exits)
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

LIB_SRCS := src/pusher.c src/module_sim.c
HEADERS  := $(wildcard include/*.h) $(wildcard tests/*.h)

.PHONY: all run test clean
all: $(BUILD)/calpush $(BUILD)/test_pusher $(BUILD)/runlimit

$(BUILD)/calpush: src/main.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) src/main.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/test_pusher: tests/test_pusher.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/test_pusher.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/runlimit: tools/runlimit.c
	@mkdir -p $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 tools/runlimit.c -o $@

run: $(BUILD)/calpush $(BUILD)/runlimit
	$(BUILD)/runlimit 9 $(BUILD)/calpush

test: $(BUILD)/test_pusher
	$(BUILD)/test_pusher

clean:
	rm -rf $(BUILD)
