# relman - release manifest lister (host tool).
#   make            build build/relman and build/test_relman
#   make run        list data/release.manifest for two output directories
#   make test       run the unit tests (exit status 0 = all pass)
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
LIB   := src/arena.c src/path.c src/manifest.c
HDRS  := include/arena.h include/path.h include/manifest.h

.PHONY: all run test clean
all: $(BUILD)/relman $(BUILD)/test_relman

$(BUILD)/relman: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/main.c $(LIB) $(LDFLAGS) -o $@

$(BUILD)/test_relman: tests/test_relman.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_relman.c $(LIB) $(LDFLAGS) -o $@

run: $(BUILD)/relman
	$(BUILD)/relman data/release.manifest out
	$(BUILD)/relman data/release.manifest dist

test: $(BUILD)/test_relman
	$(BUILD)/test_relman

clean:
	rm -rf $(BUILD)
