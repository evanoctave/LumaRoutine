# Meter-room gateway -- host build of the poller, a site simulation and the tests.
#
#   make            build everything into build/
#   make run        eight simulated minutes of the meter room (shows the symptom)
#   make test       run the tests; exit status 0 only when every check passes
#   make SAN=1 ...  same, built with AddressSanitizer + UBSan (investigation aid)
#   make clean

ifeq ($(origin CXX),default)
CXX := c++
endif
CXXSTD   := -std=c++20
WARN     := -Wall -Wextra -Wpedantic -Werror
OPT      ?= -O0 -g
CXXFLAGS := $(CXXSTD) $(WARN) $(OPT) -Iinclude -Ikit
LDFLAGS  :=

ifeq ($(SAN),1)
CXXFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS  += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/poller.cpp src/event_loop.cpp src/frame.cpp kit/sim_bus.cpp kit/alloc_count.cpp
HDRS  := $(wildcard include/*.hpp kit/*.hpp tests/*.h)

.PHONY: all run test clean

all: $(BUILD)/test_poller $(BUILD)/site_sim

$(BUILD)/test_poller: tests/test_poller.cpp $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Itests -o $@ tests/test_poller.cpp $(LIB) $(LDFLAGS)

$(BUILD)/site_sim: tools/site_sim.cpp $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ tools/site_sim.cpp $(LIB) $(LDFLAGS)

run: $(BUILD)/site_sim
	$(BUILD)/site_sim

test: $(BUILD)/test_poller
	$(BUILD)/test_poller

clean:
	rm -rf $(BUILD)
