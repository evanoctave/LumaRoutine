# Lab 4.01 - starter. Host only: any C11 compiler on Linux or macOS.
#
#   make          build the tests and the report tool
#   make test     run both test programs (this FAILS until you have done the lab)
#   make run      print the clock report computed by your clocktree.c
#   make clean
#   make CC=clang          make SAN=1   (AddressSanitizer + UBSan)
#
# solutions/lab/Makefile includes this file with SRC_DIR pointing at the reference solution.

CC       ?= cc
CFLAGS   := -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
LAB_DIR  ?= .
SRC_DIR  ?= .
REPO     ?= $(LAB_DIR)/../../../..
UTEST    := $(REPO)/reusable-libraries/c/test-framework
BUILD    := build

ifeq ($(SAN),1)
CFLAGS   += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
endif

# facts.h and clocktree.c come from SRC_DIR (your work); everything else from LAB_DIR.
INC := -I$(SRC_DIR) -I$(LAB_DIR) -I$(UTEST)

.PHONY: all test run clean
all: $(BUILD)/test_facts $(BUILD)/test_clocktree $(BUILD)/clockreport

$(BUILD):
	@mkdir -p $@

$(BUILD)/test_facts: $(LAB_DIR)/test_facts.c $(LAB_DIR)/fact_digest.h $(SRC_DIR)/facts.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(LAB_DIR)/test_facts.c -o $@

$(BUILD)/test_clocktree: $(LAB_DIR)/test_clocktree.c $(SRC_DIR)/clocktree.c $(LAB_DIR)/clocktree.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(LAB_DIR)/test_clocktree.c $(SRC_DIR)/clocktree.c -o $@

$(BUILD)/clockreport: $(LAB_DIR)/clockreport.c $(SRC_DIR)/clocktree.c $(LAB_DIR)/clocktree.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(LAB_DIR)/clockreport.c $(SRC_DIR)/clocktree.c -o $@

# Run both programs even if the first fails, then fail if either did.
test: all
	@rc=0; \
	echo "== Part A: facts.h =="; $(BUILD)/test_facts || rc=1; \
	echo "== Part B: clocktree.c =="; $(BUILD)/test_clocktree || rc=1; \
	if [ $$rc -eq 0 ]; then echo "LAB PASS"; else echo "LAB FAIL"; fi; exit $$rc

run: $(BUILD)/clockreport
	$(BUILD)/clockreport

clean:
	rm -rf $(BUILD)
