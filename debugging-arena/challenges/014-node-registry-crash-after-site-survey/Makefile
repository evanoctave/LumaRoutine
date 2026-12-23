# Gateway node registry - host build.
#   make        build build/noderegd and build/test_registry
#   make run    replay the capture from the site survey
#   make test   run the tests (exit status 0 = all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CC      ?= cc
OPT     ?= -O0 -g
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror $(OPT) -Iinclude
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/pool.c src/registry.c
HDRS  := include/pool.h include/registry.h

.PHONY: all run test clean
all: $(BUILD)/noderegd $(BUILD)/test_registry

$(BUILD)/noderegd: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/main.c $(LIB) $(LDFLAGS) -o $@

$(BUILD)/test_registry: tests/test_registry.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_registry.c $(LIB) $(LDFLAGS) -o $@

run: $(BUILD)/noderegd
	$(BUILD)/noderegd data/survey.cap

test: $(BUILD)/test_registry
	$(BUILD)/test_registry

clean:
	rm -rf $(BUILD)
