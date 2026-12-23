# Telemetry gateway - host build.
#   make            build the gateway soak program and the test program
#   make run        run the 6 s soak (killed after 9 s if it never exits)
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

LIB_SRCS := src/session.c src/uplink.c
HEADERS  := $(wildcard include/*.h) $(wildcard tests/*.h)

.PHONY: all run test clean
all: $(BUILD)/gateway $(BUILD)/test_gateway $(BUILD)/runlimit

$(BUILD)/gateway: src/main.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) src/main.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/test_gateway: tests/test_gateway.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/test_gateway.c $(LIB_SRCS) $(LDLIBS) -o $@

$(BUILD)/runlimit: tools/runlimit.c
	@mkdir -p $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 tools/runlimit.c -o $@

run: $(BUILD)/gateway $(BUILD)/runlimit
	$(BUILD)/runlimit 9 $(BUILD)/gateway

test: $(BUILD)/test_gateway
	$(BUILD)/test_gateway

clean:
	rm -rf $(BUILD)
