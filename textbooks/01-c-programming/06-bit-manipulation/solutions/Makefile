# Compiled solutions to the implementation exercises.
CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
ifdef SAN
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif

all: build/ex_solutions

build/ex_solutions: ex_solutions.c FORCE
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ ex_solutions.c

test: build/ex_solutions
	build/ex_solutions

clean:
	rm -rf build

FORCE:
.PHONY: all test clean FORCE
