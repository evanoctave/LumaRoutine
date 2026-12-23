# Lab for tb-1-03: stack gauge + stack budget.
#
#   make            build both test programs
#   make test       run them (exit status != 0 if any check fails)
#   make su         per-function stack usage of YOUR code (needed for the write-up)
#   make clean
#
# Options:  CC=clang   SAN=1 (AddressSanitizer + UBSan)
#
# SRC_DIR lets the reference solution reuse this Makefile and these tests:
#   make -C ../solutions/lab test

CC      ?= cc
SRC_DIR ?= .
LAB_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
UTEST   ?= $(LAB_DIR)../../../../reusable-libraries/c/test-framework

CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion \
           -Wstrict-prototypes -O1 -g -I$(LAB_DIR) -I$(UTEST)
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

.PHONY: all test su clean

all: test_gauge test_budget

test_gauge: $(LAB_DIR)test_gauge.c $(SRC_DIR)/stackgauge.c $(LAB_DIR)stackgauge.h
	$(CC) $(CFLAGS) -o $@ $(LAB_DIR)test_gauge.c $(SRC_DIR)/stackgauge.c $(LDFLAGS)

test_budget: $(LAB_DIR)test_budget.c $(SRC_DIR)/stackbudget.c $(LAB_DIR)stackbudget.h
	$(CC) $(CFLAGS) -o $@ $(LAB_DIR)test_budget.c $(SRC_DIR)/stackbudget.c $(LDFLAGS)

# Both programs always run, so that one failing module does not hide the other's report.
test: all
	@status=0; \
	echo "== stackgauge =="; ./test_gauge || status=1; \
	echo "== stackbudget =="; ./test_budget || status=1; \
	if [ $$status -eq 0 ]; then echo "LAB TESTS PASSED"; else echo "LAB TESTS FAILED"; fi; \
	exit $$status

su:
	@mkdir -p su
	$(CC) $(CFLAGS) -fstack-usage -c $(SRC_DIR)/stackgauge.c -o su/stackgauge.o
	$(CC) $(CFLAGS) -fstack-usage -c $(SRC_DIR)/stackbudget.c -o su/stackbudget.o
	@cat su/stackgauge.su su/stackbudget.su

clean:
	rm -f test_gauge test_budget *.o
	rm -rf su *.dSYM
