# Chapter 1.04 - Dynamic memory management: examples
#
#   make               build the demos and tests (not the deliberately broken programs)
#   make run           run every demo program
#   make test          build and run the unit tests; exit status != 0 on any failure
#   make SAN=1 test    the same under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang      use another compiler (each compiler/sanitizer pair has its own dir)
#   make bugs          build the deliberately broken programs in bugs/ (always with ASan)
#   make run-bugs      run them; each is EXPECTED to end with a sanitizer report, except
#                      bug_uninit_read, which AddressSanitizer cannot see (that is its lesson)
#   make run-bug-uninit-valgrind, make run-bug-leak-valgrind   (Linux + valgrind only)
#   make mcu           build and run the microcontroller heap demo under QEMU (see mcu/)
#   make clean
#
# Portable to Linux and macOS. LeakSanitizer and Valgrind are not available on Apple
# Silicon macOS: there bug_leak runs silently, which is why the tests count allocations.

CC      ?= cc
SAN     ?= 0
UTEST   := ../../../../reusable-libraries/c/test-framework
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS  := -std=c11 $(WARN) -O1 -g -I$(UTEST)
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
BUILD   := build/$(notdir $(CC))-san
else
BUILD   := build/$(notdir $(CC))
endif

DEMOS := alloc_basics ownership_demo ffalloc_demo arena_demo fragmentation_sim
TESTS := test_ffalloc test_arena test_image

.PHONY: all run test bugs run-bugs run-bug-uninit-valgrind run-bug-leak-valgrind mcu clean \
        run-basics run-ownership run-ffalloc run-arena run-frag

all: $(addprefix $(BUILD)/,$(DEMOS) $(TESTS))

# One rule per program: sources listed explicitly, compiled and linked in one step.
$(BUILD)/alloc_basics: 01_alloc_basics.c
$(BUILD)/ownership_demo: 02_ownership_demo.c image.c cnt_alloc.c image.h cnt_alloc.h
$(BUILD)/ffalloc_demo: 03_ffalloc_demo.c ffalloc.c ffalloc.h
$(BUILD)/arena_demo: 04_arena_demo.c arena.c arena.h
$(BUILD)/fragmentation_sim: 05_fragmentation_sim.c ffalloc.c ffalloc.h
$(BUILD)/test_ffalloc: test_ffalloc.c ffalloc.c ffalloc.h
$(BUILD)/test_arena: test_arena.c arena.c arena.h
$(BUILD)/test_image: test_image.c image.c cnt_alloc.c image.h cnt_alloc.h

$(addprefix $(BUILD)/,$(DEMOS) $(TESTS)):
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

run-basics: $(BUILD)/alloc_basics
	./$<
run-ownership: $(BUILD)/ownership_demo
	./$<
run-ffalloc: $(BUILD)/ffalloc_demo
	./$<
run-arena: $(BUILD)/arena_demo
	./$<
run-frag: $(BUILD)/fragmentation_sim
	./$<

run: run-basics run-ownership run-ffalloc run-arena run-frag

test: $(addprefix $(BUILD)/,$(TESTS))
	@status=0; for t in $(TESTS); do \
	    echo "== $$t"; ./$(BUILD)/$$t || status=1; \
	done; exit $$status

# ---- deliberately broken programs --------------------------------------------------------
# Built at -O0 so the reports name exact lines, always with AddressSanitizer, never as part
# of `all` or `test`. -fdebug-prefix-map keeps absolute paths out of the reports.
BUGS     := bug_leak bug_double_free bug_use_after_free bug_invalid_free bug_heap_overflow \
            bug_uninit_read
BUGDIR   := build/bugs
BUGFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g -fno-omit-frame-pointer \
            -fdebug-prefix-map=$(CURDIR)=.

bugs: $(addprefix $(BUGDIR)/,$(BUGS)) $(BUGDIR)/bug_uninit_read_plain $(BUGDIR)/bug_leak_plain

$(BUGDIR)/%: bugs/%.c
	@mkdir -p $(BUGDIR)
	$(CC) $(BUGFLAGS) -fsanitize=address $< -o $@

# The same sources without any sanitizer: Valgrind needs an uninstrumented binary.
$(BUGDIR)/%_plain: bugs/%.c
	@mkdir -p $(BUGDIR)
	$(CC) $(BUGFLAGS) $< -o $@

run-bugs: bugs
	@for b in $(BUGS); do \
	    echo; echo "################ $$b"; \
	    ./$(BUGDIR)/$$b; echo "[exit status $$?]"; \
	done; true

run-bug-uninit-valgrind: $(BUGDIR)/bug_uninit_read_plain
	-valgrind --track-origins=yes ./$<

run-bug-leak-valgrind: $(BUGDIR)/bug_leak_plain
	-valgrind --leak-check=full ./$<

mcu:
	$(MAKE) -C mcu run
	$(MAKE) -C mcu run-unchecked

clean:
	rm -rf build
	$(MAKE) -C mcu clean
