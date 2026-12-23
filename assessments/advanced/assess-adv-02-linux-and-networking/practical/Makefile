CC ?= cc
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror

.PHONY: all test run clean
all: build/tallyd

build/tallyd: src/tallyd.c
	@mkdir -p build
	$(CC) $(CFLAGS) $< -o $@

run: build/tallyd
	./build/tallyd 0 10000

test: build/tallyd
	python3 tests/test_tallyd.py

clean:
	rm -rf build
