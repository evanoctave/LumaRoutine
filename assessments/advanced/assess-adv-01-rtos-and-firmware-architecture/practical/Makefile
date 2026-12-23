CC ?= cc
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-sanitize-recover=all

.PHONY: all run test clean
all: build/test_rta

build/test_rta: src/rta.c tests/test_rta.c include/rta.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Iinclude src/rta.c tests/test_rta.c -o $@

run test: build/test_rta
	./build/test_rta

clean:
	rm -rf build
