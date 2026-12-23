# make test                                  -> your code in src/
# make test SRC=../solutions/lab/src         -> the reference solution
CC     ?= cc
SRC    ?= src
CFLAGS := -std=c11 -g -O1 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -Iinclude
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif

all: build/test_lab

build/test_lab: tests/test_lab.c $(SRC)/pwmplan.c $(SRC)/tpool.c include/*.h FORCE
	mkdir -p build
	$(CC) $(CFLAGS) tests/test_lab.c $(SRC)/pwmplan.c $(SRC)/tpool.c -o $@

test: build/test_lab
	./build/test_lab

clean:
	rm -rf build

FORCE:
.PHONY: all test clean FORCE
