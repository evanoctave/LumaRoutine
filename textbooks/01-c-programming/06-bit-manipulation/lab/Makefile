# Lab: bit utilities, register-field packer, bit writer.
#   make test                            test your bitlab.c
#   make test SRC_DIR=../solutions/lab   same tests against the reference
#   make SAN=1 test                      with AddressSanitizer + UBSan
CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
SRC_DIR ?= .
ifdef SAN
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif

all: build/test_bitlab

# FORCE: SRC_DIR, CC and SAN may differ between invocations.
build/test_bitlab: test_bitlab.c bitlab.h $(SRC_DIR)/bitlab.c FORCE
	mkdir -p build
	$(CC) $(CFLAGS) -I. -o $@ test_bitlab.c $(SRC_DIR)/bitlab.c

test: build/test_bitlab
	build/test_bitlab

clean:
	rm -rf build

FORCE:
.PHONY: all test clean FORCE
