# Debugging Arena 023 - reflow oven heater bank (C++20)
#
#   make            build the simulator and the tests
#   make run        simulate the six-zone XL oven (reproduces the report)
#   make run4       simulate the standard four-zone oven (works)
#   make test       run the test suite (exit status 0 only when the defect is fixed)
#   make clean
#
# The simulator is built like the product (no instrumentation). The tests are built with
# AddressSanitizer and UndefinedBehaviorSanitizer so that every lifetime error is fatal at
# the access, independent of what the system allocator happens to do with freed memory.

CXX      ?= c++
BUILD    ?= build
CXXSTD   := -std=c++20
WARN     := -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -O1 -g
CPPFLAGS := -Iinclude
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

LIB_SRCS := src/scheduler.cpp src/zone.cpp src/heater_bank.cpp
HEADERS  := $(wildcard include/*.hpp)

.PHONY: all run run4 test clean
all: $(BUILD)/oven_sim $(BUILD)/test_heater_bank

$(BUILD)/oven_sim: src/oven_sim.cpp $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXSTD) $(WARN) $(CXXFLAGS) $(CPPFLAGS) src/oven_sim.cpp $(LIB_SRCS) -o $@

$(BUILD)/test_heater_bank: tests/test_heater_bank.cpp $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXSTD) $(WARN) $(CXXFLAGS) $(SANFLAGS) $(CPPFLAGS) tests/test_heater_bank.cpp $(LIB_SRCS) -o $@

run: $(BUILD)/oven_sim
	./$(BUILD)/oven_sim 6

run4: $(BUILD)/oven_sim
	./$(BUILD)/oven_sim 4

# detect_leaks=0: LeakSanitizer does not exist on every platform and is not what is tested.
test: $(BUILD)/test_heater_bank
	ASAN_OPTIONS=detect_leaks=0 ./$(BUILD)/test_heater_bank

clean:
	rm -rf build
