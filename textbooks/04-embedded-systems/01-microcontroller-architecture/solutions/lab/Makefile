# Lab 4.01 - reference solution. Builds the lab's own tests (../../lab) against the solution
# files in this directory, so "the tests pass with the reference solution" is one command:
#
#   make test
#   make digests     regenerate the digest rows of ../../lab/test_facts.c from facts.h
LAB_DIR := ../../lab
SRC_DIR := .
REPO    := ../../../../..
include $(LAB_DIR)/Makefile

.PHONY: digests
digests: | $(BUILD)
	$(CC) $(CFLAGS) $(INC) gen_digests.c -o $(BUILD)/gen_digests
	$(BUILD)/gen_digests
