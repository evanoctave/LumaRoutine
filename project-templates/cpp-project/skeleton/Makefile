# Thin wrapper over the CMake presets; all build logic is in CMakeLists.txt.
PRESET ?= debug
ifeq ($(SAN),1)
PRESET := asan-ubsan
endif

.PHONY: all configure build test release asan format format-check tidy clean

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

format format-check tidy: configure
	cmake --build --preset $(PRESET) --target $@

clean:
	cmake -E rm -rf build
