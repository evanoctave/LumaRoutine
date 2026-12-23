# Examples for tb-1-03 "The memory model: stack, heap and static storage".
#
#   make                 build every host example (gcc or clang, Linux or macOS)
#   make run             run the well-defined examples
#   make test            run them and check exit statuses; check that the overflow demo dies
#   make inspect         size / nm / objdump -h on storage_map   (binutils; see README for macOS)
#   make su              per-function stack usage (-fstack-usage) of frames.c and vla_frame.c
#   make overflow        run the deliberate stack overflow         (expected to crash)
#   make bug-dangling    run the deliberate dangling-pointer bug   (undefined behaviour)
#   make bug-dangling-O2 show gcc -O2 diagnosing that same file    (clang stays silent)
#   make bug-rodata      run the deliberate write to a literal     (expected to crash)
#   make bug-return-local  show the compiler rejecting `return &local`
#   make mcu-run         build and run the Cortex-M3 demo under QEMU (see mcu/Makefile)
#   make clean
#
# Options:  CC=clang   SAN=1 (AddressSanitizer + UBSan)   OPT=-O2

CC      ?= cc
OPT     ?= -O0
WARN    := -Wall -Wextra -Wpedantic -Werror
CFLAGS  := -std=c11 $(WARN) $(OPT) -g
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

GOOD := storage_map frames alignment static_local vla_frame
BUGS := bug_dangling bug_stack_overflow bug_rodata_write

.PHONY: all run test inspect su overflow bug-dangling bug-dangling-O2 bug-rodata \
        bug-return-local \
        mcu mcu-run mcu-inspect clean

all: $(GOOD) $(BUGS)

storage_map: storage_map.c storage_other.c storage_other.h
	$(CC) $(CFLAGS) -o $@ storage_map.c storage_other.c $(LDFLAGS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# The bug demos are always built unoptimised: their behaviour is undefined, and -O0 keeps
# the frames laid out the way the comments describe. (gcc -O2 also REJECTS bug_dangling.c,
# which is worth seeing once: make bug-dangling-O2.)
$(BUGS): %: %.c
	$(CC) $(CFLAGS) -O0 -o $@ $< $(LDFLAGS)

run: $(GOOD)
	@for p in $(GOOD); do echo "=== ./$$p ==="; ./$$p || exit 1; echo; done

# The overflow demo must NOT exit normally. A shell reports death by signal N as 128 + N
# (139 = 128 + 11 for SIGSEGV on Linux); AddressSanitizer reports and exits with 1.
test: all
	@for p in $(GOOD); do \
	    if ./$$p > /dev/null; then echo "PASS  $$p exits 0"; \
	    else echo "FAIL  $$p"; exit 1; fi; \
	done
	@if ./bug_stack_overflow 200 > /dev/null 2>&1; then \
	    echo "PASS  bug_stack_overflow 200 (shallow) returns normally"; \
	else echo "FAIL  shallow recursion should succeed"; exit 1; fi
	@./bug_stack_overflow > /dev/null 2>&1; status=$$?; \
	if [ $$status -ne 0 ]; then \
	    echo "PASS  bug_stack_overflow (deep) was killed, status $$status"; \
	else echo "FAIL  deep recursion returned normally"; exit 1; fi

inspect: storage_map
	size storage_map
	@echo
	objdump -h storage_map | grep -E 'Idx|\.text|\.rodata|\.tdata|\.data|\.bss'
	@echo
	nm -n storage_map | grep -E ' _?(main|nested|next_ticket|k_limit|k_banner|g_initialized|g_zeroed|s_file_counter|s_big_buffer|s_message|t_per_thread|(next_ticket\.)?ticket(\.[0-9]+)?)$$'

# -fstack-usage writes one .su file next to each object file:
#   file:line:column:function <TAB> bytes <TAB> static | dynamic | dynamic,bounded
su:
	@mkdir -p su
	$(CC) -std=c11 $(WARN) $(OPT) -fstack-usage -c frames.c -o su/frames.o
	$(CC) -std=c11 $(WARN) $(OPT) -fstack-usage -c vla_frame.c -o su/vla_frame.o
	@echo "--- su/frames.su ---";    cat su/frames.su
	@echo "--- su/vla_frame.su ---"; cat su/vla_frame.su

overflow: bug_stack_overflow
	@echo "stack size limit of this shell (ulimit -s, KiB): $$(ulimit -s)"
	@./bug_stack_overflow 2> overflow.log; status=$$?; \
	grep -E '^depth' overflow.log | tail -n 3; \
	grep -E 'ERROR: AddressSanitizer|^SUMMARY' overflow.log; \
	rm -f overflow.log; \
	echo "exit status: $$status  (128 + signal number when killed by a signal)"

bug-dangling: bug_dangling
	-ASAN_OPTIONS=detect_stack_use_after_return=1 ./bug_dangling

bug-dangling-O2:
	-$(CC) -std=c11 $(WARN) -O2 -c bug_dangling.c -o bug_dangling_O2.o

bug-rodata: bug_rodata_write
	-./bug_rodata_write

bug-return-local:
	-$(CC) $(CFLAGS) -o bug_return_local bug_return_local.c $(LDFLAGS)

mcu:
	$(MAKE) -C mcu

mcu-run:
	$(MAKE) -C mcu run

mcu-inspect:
	$(MAKE) -C mcu inspect

clean:
	rm -f $(GOOD) $(BUGS) bug_return_local *.o *.su overflow.log
	rm -rf su *.dSYM
	$(MAKE) -C mcu clean
