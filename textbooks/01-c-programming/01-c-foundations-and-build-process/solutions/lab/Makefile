# solutions/lab/Makefile - reference solution for the chapter 1.01 lab.
#
#   make            build build/ttool
#   make run        build, then convert a few sample pairs
#   make test       run the self-check (tests/run_tests.sh)
#   make clean      delete build/
#   make SAN=1      build with AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang   use another compiler

.DEFAULT_GOAL := all

CSTD     := -std=c11
WARNINGS := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude
CFLAGS   := $(CSTD) $(WARNINGS) -Og -g
LDFLAGS  :=
BUILD    := build

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

SRCS := src/main.c src/ticktime.c
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)

.PHONY: all run test clean

all: $(BUILD)/ttool

$(BUILD)/ttool: $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

# Both sources include ticktime.h, so it is a prerequisite of every object. With more headers
# this hand-written list stops scaling; chapter 3.08 replaces it with compiler-generated
# dependency files (-MMD -MP).
$(BUILD)/%.o: src/%.c include/ticktime.h
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

run: all
	printf '360000 100\n4294967296 1000\n' | ./$(BUILD)/ttool

# CC is handed to the script through the environment so that "make test CC=clang" tests
# with clang.
test:
	@CC="$(CC)" sh tests/run_tests.sh

clean:
	rm -rf $(BUILD)
