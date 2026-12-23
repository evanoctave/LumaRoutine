CC     ?= cc
CFLAGS := -std=c11 -g -O1 -Wall -Wextra -Wpedantic -Werror
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BINS := build/ex04_wrap build/ex07_meter build/ex10_micros64

all: $(BINS)
build/%: %.c
	@mkdir -p build
	$(CC) $(CFLAGS) $< -o $@
test: all
	./build/ex04_wrap && ./build/ex07_meter && ./build/ex10_micros64
clean:
	rm -rf build
.PHONY: all test clean
