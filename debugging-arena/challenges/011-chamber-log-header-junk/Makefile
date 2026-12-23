# Chamber logger - host build.
#   make            build build/chamberlog and build/test_datalog
#   make run        print the CSV the logger produces (control characters made visible)
#   make test       run the unit tests (exit status 0 = all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CC      ?= cc
OPT     ?= -O0 -g
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror $(OPT) -Iinclude
LDFLAGS :=
ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/datalog.c
HDRS  := include/datalog.h

.PHONY: all run test clean
all: $(BUILD)/chamberlog $(BUILD)/test_datalog

$(BUILD)/chamberlog: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) src/main.c $(LIB) $(LDFLAGS) -o $@

$(BUILD)/test_datalog: tests/test_datalog.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) tests/test_datalog.c $(LIB) $(LDFLAGS) -o $@

# cat -v shows bytes that are not printable ASCII as ^X / M-x instead of sending them to the terminal
run: $(BUILD)/chamberlog
	$(BUILD)/chamberlog > $(BUILD)/chamber.csv
	cat -v $(BUILD)/chamber.csv

test: $(BUILD)/test_datalog
	$(BUILD)/test_datalog

clean:
	rm -rf $(BUILD)
