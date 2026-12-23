# Compiled solutions for the tb-1-03 exercises (read solutions.md first).
#
#   make            build everything
#   make test       run every solution and check its result
#   make clean
#
# Options: CC=clang   SAN=1 (not applied to ex11, which handles SIGSEGV itself)
# The lab's reference solution is separate: make -C lab test

CC      ?= cc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g
LDFLAGS :=
SANFLAGS :=

ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

PROGS := ex04_label ex06_ip_str ex07_depth_guard ex09_status ex11_altstack

.PHONY: all test clean

all: $(PROGS)

ex04_label: ex04_label.c
	$(CC) $(CFLAGS) $(SANFLAGS) -o $@ $<

ex06_ip_str: ex06_ip_str.c
	$(CC) $(CFLAGS) $(SANFLAGS) -o $@ $<

# -O0: the exercise is about real stack frames; keep one frame per recursion level.
# Under SAN=1 it must run with detect_stack_use_after_return=0 (set by `make test`):
# with that check on, AddressSanitizer moves address-taken locals to a separate "fake
# stack", so the address of a local no longer says where the real stack pointer is.
ex07_depth_guard: ex07_depth_guard.c
	$(CC) $(CFLAGS) -O0 $(SANFLAGS) -o $@ $<

ex09_status: ex09_main.c ex09_status.c ex09_status.h
	$(CC) $(CFLAGS) $(SANFLAGS) -o $@ ex09_main.c ex09_status.c

# -O0 and no sanitizer: the infinite recursion is deliberate and must really overflow.
ex11_altstack: ex11_altstack.c
	$(CC) $(CFLAGS) -O0 -Wno-infinite-recursion -o $@ $<

test: all
	./ex04_label
	./ex06_ip_str
	ASAN_OPTIONS=detect_stack_use_after_return=0 ./ex07_depth_guard
	./ex09_status
	./ex11_altstack --no-overflow
	@./ex11_altstack; status=$$?; \
	if [ $$status -eq 3 ]; then echo "ex11: PASS (overflow reported, exit status 3)"; \
	else echo "ex11: FAIL (exit status $$status, expected 3)"; exit 1; fi

clean:
	rm -f $(PROGS) *.o
	rm -rf *.dSYM
