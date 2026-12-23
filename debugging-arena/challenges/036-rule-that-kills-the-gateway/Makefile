# dbg-036 - telemetry gateway subscription rules
#
#   make            build gwsim and the test program
#   make run        replay the rules file from the incident (reproduces the report)
#   make test       run the tests; exit status 0 only when every case passes
#   make SAN=1 ...  the same with AddressSanitizer + UBSan (investigation aid)
#   make clean

CC      ?= cc
OPT     ?= -O1
BUILD   ?= build
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror $(OPT) -g -Iinclude
LDFLAGS :=
LDLIBS  := -pthread

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

.PHONY: all run test clean
all: $(BUILD)/gwsim $(BUILD)/test_filter

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/filter.o: src/filter.c include/filter.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gwsim: src/gwsim.c $(BUILD)/filter.o include/filter.h
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(BUILD)/filter.o $(LDLIBS) -o $@

$(BUILD)/test_filter: tests/test_filter.c tests/small_stack.h $(BUILD)/filter.o include/filter.h
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(BUILD)/filter.o $(LDLIBS) -o $@

run: $(BUILD)/gwsim
	./$(BUILD)/gwsim data/incident-rules.txt

test: $(BUILD)/test_filter
	./$(BUILD)/test_filter

clean:
	rm -rf $(BUILD)
