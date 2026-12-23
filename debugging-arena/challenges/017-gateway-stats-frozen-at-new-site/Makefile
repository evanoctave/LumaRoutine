# gwstats - telemetry gateway core, replay tool and unit tests (host)
#
#   make            build build/gwstats
#   make run        replay data/capture.txt with the factory config, then with the site B config
#   make test       build the unit tests with AddressSanitizer + UBSan and run them
#                   (exit status 0 only when they all pass)
#   make SAN=1 run  the replay tool itself under the sanitizers
#   make clean
CC       ?= cc
CFLAGS   ?= -O0 -g
CSTD     := -std=c11
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude
SANITIZE := -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
ifeq ($(SAN),1)
SANFLAGS := $(SANITIZE)
endif

BUILD := build
SRCS  := src/chan_registry.c src/gateway.c
HDRS  := $(wildcard include/*.h)

.PHONY: all run test clean
all: $(BUILD)/gwstats

$(BUILD)/gwstats: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

# The tests are always built with the sanitizers. Leak checking is switched off so that the
# result is the same on Linux and macOS (LeakSanitizer does not exist on Apple Silicon);
# the tests count what they need to count themselves.
$(BUILD)/test_gateway: $(SRCS) tests/test_gateway.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANITIZE) $(CPPFLAGS) $(SRCS) tests/test_gateway.c -o $@

run: $(BUILD)/gwstats
	$(BUILD)/gwstats data/factory.conf data/capture.txt
	@echo
	$(BUILD)/gwstats data/site_b.conf data/capture.txt

test: $(BUILD)/test_gateway
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/test_gateway

clean:
	rm -rf $(BUILD)
