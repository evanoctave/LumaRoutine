# hubconf - configuration reader of sensorhubd, check tool and unit tests (host, C++20)
#
#   make            build build/hubconf-check
#   make run        show what the reader makes of data/sensorhub.conf (the reported symptom)
#   make test       build and run the unit tests (exit status 0 only when they all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CXX      ?= c++
CXXFLAGS ?= -O0 -g
CXXSTD   := -std=c++20
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

BUILD := build
SRCS  := src/config.cpp
HDRS  := $(wildcard include/hubconf/*.hpp)

.PHONY: all run test clean
all: $(BUILD)/hubconf-check

$(BUILD)/hubconf-check: $(SRCS) src/main.cpp $(HDRS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXSTD) $(WARN) $(CXXFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.cpp -o $@

$(BUILD)/test_config: $(SRCS) tests/test_config.cpp $(HDRS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXSTD) $(WARN) $(CXXFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_config.cpp -o $@

run: $(BUILD)/hubconf-check
	$(BUILD)/hubconf-check data/sensorhub.conf

test: $(BUILD)/test_config
	$(BUILD)/test_config

clean:
	rm -rf $(BUILD)
