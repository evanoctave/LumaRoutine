# dbg-038 - scheduler plan loader
#
#   make            build schedsim and the test program
#   make run        reload the two site plans the way the daemon does on SIGHUP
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
all: $(BUILD)/schedsim $(BUILD)/test_plan

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/plan.o: src/plan.c include/plan.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/schedsim: src/schedsim.c $(BUILD)/plan.o include/plan.h
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(BUILD)/plan.o $(LDLIBS) -o $@

$(BUILD)/test_plan: tests/test_plan.c tests/small_stack.h $(BUILD)/plan.o include/plan.h
	$(CC) $(CFLAGS) -pthread $(LDFLAGS) $< $(BUILD)/plan.o $(LDLIBS) -o $@

run: $(BUILD)/schedsim
	./$(BUILD)/schedsim data/site-a plant.plan
	./$(BUILD)/schedsim data/site-b plant.plan

test: $(BUILD)/test_plan
	./$(BUILD)/test_plan

clean:
	rm -rf $(BUILD)
