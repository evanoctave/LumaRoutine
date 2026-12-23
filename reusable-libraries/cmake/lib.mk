# Thin Make wrapper around CMake, included by every library's Makefile:
#
#     include ../../cmake/lib.mk
#
#   make            configure + build (Debug)
#   make test       build and run the unit tests            (exit status != 0 on failure)
#   make SAN=1 test same, under AddressSanitizer + UndefinedBehaviorSanitizer (separate build dir)
#   make TSAN=1 test same, under ThreadSanitizer
#   make CC=clang   choose the compiler
#   make clean
BUILD_DIR := build
CMAKE_ARGS :=
ifeq ($(SAN),1)
  BUILD_DIR := build-san
  CMAKE_ARGS += -DEOS_SANITIZERS=ON
endif
ifeq ($(TSAN),1)
  BUILD_DIR := build-tsan
  CMAKE_ARGS += -DEOS_TSAN=ON
endif

.PHONY: all test clean
all:
	cmake -S . -B $(BUILD_DIR) $(CMAKE_ARGS) > /dev/null
	cmake --build $(BUILD_DIR) --parallel

test: all
	ctest --test-dir $(BUILD_DIR) --output-on-failure

clean:
	rm -rf build build-san build-tsan
