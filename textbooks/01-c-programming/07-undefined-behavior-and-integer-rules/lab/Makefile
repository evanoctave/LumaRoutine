# Lab for tb-1-07-undefined-behavior-and-integer-rules.
#   make test            run every test under ASan + UBSan
#   make test-trim       run one test
#   make strict          compile your file with conversion warnings as errors
# SRC and BUILD exist so that another copy of integer_bugs.c can be tested.
CC ?= cc
SRC ?= integer_bugs.c
BUILD ?= build/$(notdir $(CC))
# -fsigned-char: plain char is unsigned on Arm and signed on x86; fixing it
# makes the tests behave the same on every host.
CFLAGS := -std=c11 -Wall -Wextra -g -O1 -fsigned-char \
          -fsanitize=address,undefined -fno-sanitize-recover=all -I.
STRICT := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wconversion \
          -Wsign-conversion -Wsign-compare -Wshadow -fsigned-char -O2 -I.
TESTS := area midpoint be32 trim deadline record alloc sum histogram ring limit ticks

all: $(BUILD)/test_lab

$(BUILD)/test_lab: test_lab.c $(SRC) integer_bugs.h FORCE
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ test_lab.c $(SRC)

test: $(BUILD)/test_lab
	@failed=0; total=0; \
	for t in $(TESTS); do \
	  total=$$((total + 1)); \
	  if $(BUILD)/test_lab $$t; then echo "PASS $$t"; \
	  else echo "FAIL $$t"; failed=$$((failed + 1)); fi; \
	done; \
	echo "$$((total - failed)) of $$total passed"; \
	test $$failed -eq 0

test-%: $(BUILD)/test_lab
	$(BUILD)/test_lab $*

strict:
	@mkdir -p $(BUILD)
	$(CC) $(STRICT) -c -o $(BUILD)/strict.o $(SRC)

clean:
	rm -rf build

FORCE:

.PHONY: all test strict clean FORCE
