# Compiled solutions to the implementation exercises of chapter 4.01 (exercises 6, 7, 11).
#   make test     build and run the tests          make clean
#   make CC=clang                                   make SAN=1
# The lab's reference solution has its own Makefile in lab/.
CC      ?= cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
UTEST   := ../../../../reusable-libraries/c/test-framework
BUILD   := build

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
endif

SRCS := reset_cause.c bitband.c pll_solver.c

.PHONY: all test clean
all: $(BUILD)/test_solutions

$(BUILD)/test_solutions: test_solutions.c $(SRCS) ex_solutions.h $(UTEST)/utest.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(UTEST) test_solutions.c $(SRCS) -o $@

test: all
	$(BUILD)/test_solutions

clean:
	rm -rf $(BUILD)
