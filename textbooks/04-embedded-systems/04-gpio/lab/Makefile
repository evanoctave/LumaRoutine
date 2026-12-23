# tb-4-04-gpio lab. Host build; no hardware and no cross-compiler needed.
#   make test          build and run all three acceptance suites (exit status != 0 on failure)
#   make test-pins     task A only        make test-button   task B only        make test-app   task C only
#   make clean
# Options: CC=clang   SAN=1 (AddressSanitizer + UndefinedBehaviorSanitizer)
#
# SRC and INC can be overridden; solutions/lab/Makefile uses that to run these same tests
# against the reference solution.

CC      ?= cc
LAB     ?= .
SRC     ?= $(LAB)/src
INC     ?= -I$(LAB)/include
UTEST   := $(LAB)/../../../../reusable-libraries/c/test-framework
BUILD   ?= build
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O1 -g \
           $(INC) -I$(LAB)/include -I$(LAB)/tests -I$(UTEST)
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
LDFLAGS += -fsanitize=address,undefined
endif

MOCK := $(LAB)/tests/mock_mmio.c
DEPS := $(wildcard $(LAB)/include/*.h) $(wildcard $(LAB)/tests/*.h) $(wildcard $(SRC)/../include/*.h) $(UTEST)/utest.h

.PHONY: all test test-pins test-button test-app clean
all: $(BUILD)/test_pins $(BUILD)/test_button $(BUILD)/test_app

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_pins: $(LAB)/tests/test_pins.c $(SRC)/pins.c $(MOCK) $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(LAB)/tests/test_pins.c $(SRC)/pins.c $(MOCK) $(LDFLAGS) -o $@

$(BUILD)/test_button: $(LAB)/tests/test_button.c $(SRC)/button.c $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(LAB)/tests/test_button.c $(SRC)/button.c $(LDFLAGS) -o $@

$(BUILD)/test_app: $(LAB)/tests/test_app.c $(SRC)/app.c $(SRC)/pins.c $(SRC)/button.c $(MOCK) $(DEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(LAB)/tests/test_app.c $(SRC)/app.c $(SRC)/pins.c $(SRC)/button.c $(MOCK) $(LDFLAGS) -o $@

test-pins: $(BUILD)/test_pins
	$(BUILD)/test_pins

test-button: $(BUILD)/test_button
	$(BUILD)/test_button

test-app: $(BUILD)/test_app
	$(BUILD)/test_app

# Run all three even if an earlier one fails, then report the combined status.
test: all
	@status=0; \
	for t in test_pins test_button test_app; do \
	    echo "== $$t"; $(BUILD)/$$t || status=1; \
	done; \
	if [ $$status -eq 0 ]; then echo "LAB: ALL SUITES PASS"; else echo "LAB: FAILING (see above)"; fi; \
	exit $$status

clean:
	rm -rf $(BUILD)
