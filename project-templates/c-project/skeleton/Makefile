# Thin wrapper over the CMake presets; all build logic is in CMakeLists.txt.
PRESET ?= debug
ifeq ($(SAN),1)
PRESET := asan-ubsan
endif

.PHONY: all configure build test release asan cross format format-check tidy cppcheck docs clean

all: build

configure:
	cmake --preset $(PRESET)

build: configure
	cmake --build --preset $(PRESET) --parallel

test: build
	ctest --preset $(PRESET)

release:
	$(MAKE) test PRESET=release

asan:
	$(MAKE) test PRESET=asan-ubsan

cross:
	$(MAKE) test PRESET=cross-aarch64

format format-check tidy cppcheck docs: configure
	cmake --build --preset $(PRESET) --target $@

clean:
	cmake -E rm -rf build
