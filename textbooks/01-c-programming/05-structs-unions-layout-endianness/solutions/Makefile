# Exercise solutions. make test builds and runs every one (assert-based).
CC     ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O1
ifdef SAN
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BINS := $(addprefix build/,ex01_layout ex02_union ex04_config ex05_endian ex07_parse ex08_tlv ex11_opaque)

all: $(BINS)

build/%: %.c
	mkdir -p build
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

build/ex11_opaque: ex11_gate.c ex11_gate.h

test: all
	@for b in $(BINS); do echo "== $$b"; ./$$b || exit 1; done

clean:
	rm -rf build
	$(MAKE) -C lab clean

.PHONY: all test clean
