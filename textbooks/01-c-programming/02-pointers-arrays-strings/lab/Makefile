# Lab 1.02 - strkit
#
#   make            compile strkit.c and the tests
#   make test       run the tests (exit status 0 only when every check passes)
#   make SAN=1 test same, under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang   use another compiler
#   make clean
#
# SRC lets the reference solution reuse this Makefile's flags and tests.

CC      ?= cc
SRC     ?= strkit.c
INC     ?= .
TESTS   ?= tests/test_strkit.c
UTEST   ?= ../../../../reusable-libraries/c/test-framework
B       ?= build

CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
OPT     ?= -O1 -g
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
endif
CFLAGS  := $(CSTD) $(WARN) $(OPT) $(SANFLAGS)

.PHONY: all test clean

all: $(B)/test_strkit

$(B):
	mkdir -p $@

$(B)/test_strkit: $(SRC) $(INC)/strkit.h $(TESTS) | $(B)
	$(CC) $(CFLAGS) -I$(INC) -I$(UTEST) $(TESTS) $(SRC) -o $@

test: $(B)/test_strkit
	$(B)/test_strkit

clean:
	rm -rf $(B)
