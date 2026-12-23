# Compiled parts of the exercise solutions: make | make test | make clean
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -g
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
PROGS = ex05_predict ex08_movavg ex09_linearity

all: $(PROGS)

$(PROGS): %: %.c
	$(CC) $(CFLAGS) -o $@ $<

test: all
	./ex05_predict
	./ex08_movavg
	./ex09_linearity

clean:
	rm -f $(PROGS)
	rm -rf *.dSYM

.PHONY: all test clean
