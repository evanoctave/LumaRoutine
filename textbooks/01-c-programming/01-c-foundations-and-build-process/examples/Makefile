# examples/Makefile - builds and runs every example of chapter 1.01.
#
#   make              build every example (single-file programs into build/, plus battmon/)
#   make run          build, then run every example
#   make test         build, run, and compare the deterministic outputs with expected/
#   make diagnostics  compile the deliberately wrong files in diagnostics/ and show the warnings
#   make link-errors  provoke the two classic linker errors (both links MUST fail)
#   make arm          cross-compile battmon/adc_scale.c for a Cortex-M4 (needs arm-none-eabi-gcc)
#   make clean        delete everything make created
#   make SAN=1 ...    same targets under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang ... use another compiler (CC is a built-in make variable; its default is cc)
#
# Command-line variables such as CC=clang and SAN=1 are passed on to the battmon sub-make
# automatically.

CSTD     := -std=c11
WARNINGS := -Wall -Wextra -Wpedantic -Werror
CFLAGS   := $(CSTD) $(WARNINGS) -Og -g
LDFLAGS  :=
BUILD    := build

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
BUILD   := build-san
endif

# Programs whose output is the same on every platform: checked against expected/<name>.txt.
CHECKED := operators control_flow scope_init from_cpp
# Programs whose output legitimately depends on the platform or the compiler: run only.
VARYING := types_tour format_io eval_order
PROGS   := $(CHECKED) $(VARYING)
BINS    := $(PROGS:%=$(BUILD)/%)

.PHONY: all run test diagnostics link-errors arm clean

all: $(BINS)
	$(MAKE) -C battmon all

# Single-file programs: compile and link in one compiler-driver invocation.
$(BUILD)/%: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) $< -o $@

run: all
	@for p in $(PROGS); do echo "=== $$p"; ./$(BUILD)/$$p || exit 1; done
	@echo "=== battmon"
	@$(MAKE) -C battmon run

test: all
	@for p in $(VARYING); do \
	    ./$(BUILD)/$$p > $(BUILD)/$$p.out || { echo "FAIL $$p (non-zero exit)"; exit 1; }; \
	    echo "ok   $$p (ran, exit status 0)"; \
	done
	@for p in $(CHECKED); do \
	    ./$(BUILD)/$$p > $(BUILD)/$$p.out || { echo "FAIL $$p (non-zero exit)"; exit 1; }; \
	    diff expected/$$p.txt $(BUILD)/$$p.out || { echo "FAIL $$p (output differs)"; exit 1; }; \
	    echo "ok   $$p (output matches expected/$$p.txt)"; \
	done
	@$(MAKE) -C battmon test
	@echo "examples: all checks passed"

# Deliberately wrong code. No -Werror, so every warning is shown instead of stopping at the
# first file. -O2 because GCC finds the uninitialised variable only when it optimises;
# -Wimplicit-fallthrough is named because Clang does not include it in -Wextra.
diagnostics:
	@mkdir -p $(BUILD)
	@for f in diagnostics/bug_*.c; do \
	    echo "---- $(CC) $$f"; \
	    $(CC) $(CSTD) -Wall -Wextra -Wpedantic -Wimplicit-fallthrough -O2 -c $$f \
	        -o $(BUILD)/diag.o || true; \
	done

# Both programs compile cleanly and must FAIL to link. The recipe fails only if a link
# unexpectedly succeeds.
L := $(BUILD)/linkerr
link-errors:
	@mkdir -p $(L)
	$(CC) $(CFLAGS) -c linkerr/undef_main.c -o $(L)/undef_main.o
	@echo "---- link 1: a declared but never defined function"
	@if $(CC) $(LDFLAGS) $(L)/undef_main.o -o $(L)/undef; then \
	    echo "UNEXPECTED: link succeeded"; exit 1; else echo "(link failed, as intended)"; fi
	$(CC) $(CFLAGS) -c linkerr/dup_a.c -o $(L)/dup_a.o
	$(CC) $(CFLAGS) -c linkerr/dup_b.c -o $(L)/dup_b.o
	@echo "---- link 2: the same external object defined in two translation units"
	@if $(CC) $(LDFLAGS) $(L)/dup_a.o $(L)/dup_b.o -o $(L)/dup; then \
	    echo "UNEXPECTED: link succeeded"; exit 1; else echo "(link failed, as intended)"; fi

arm:
	@$(MAKE) -C battmon arm

clean:
	rm -rf build build-san
	$(MAKE) -C battmon clean
