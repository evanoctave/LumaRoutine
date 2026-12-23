# Examples for chapter 1.02 - Pointers, arrays and strings.
#
#   make              build every correct example into build/
#   make run          build and run them all
#   make test         build and run the unit tests of the worked example (kvline/)
#   make SAN=1 ...    same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang     use another compiler
#   make asm          write build/08_restrict.s (optimised assembly for section 9)
#   make bugs         build the deliberately broken programs in bugs/ with sanitizers
#   make run-bugs     run each of them and show the sanitizer report
#   make run-blindspot  an overflow AddressSanitizer cannot see (bugs/bug_intra_object.c)
#   make clean
#
# Everything outside bugs/ must compile with zero warnings (-Werror). The programs in
# bugs/ contain undefined behaviour on purpose; they are built without -Werror and are
# never part of `all`, `run` or `test`.

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
OPT     ?= -O1 -g
UTEST   ?= ../../../../reusable-libraries/c/test-framework
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined

ifeq ($(SAN),1)
CFLAGS_SAN := $(SANFLAGS)
endif

CFLAGS  := $(CSTD) $(WARN) $(OPT) $(CFLAGS_SAN)
B       := build

EXAMPLES := 01_object_model 02_pointer_arithmetic 03_array_decay 04_layouts \
            05_const_and_typedef 06_void_and_alignment 07_strings 08_restrict
BUGS     := bug_off_by_one bug_strcpy_overflow bug_missing_nul bug_dangling_scope \
            bug_dangling_return bug_use_after_free bug_uninit_pointer bug_misaligned

EXAMPLE_BINS := $(addprefix $(B)/,$(EXAMPLES))
BUG_BINS     := $(addprefix $(B)/bugs/,$(BUGS))

.PHONY: all run test asm bugs run-bugs run-blindspot clean

all: $(EXAMPLE_BINS) $(B)/kv_demo $(B)/test_kvline

$(B) $(B)/bugs:
	mkdir -p $@

$(B)/%: %.c | $(B)
	$(CC) $(CFLAGS) $< -o $@

$(B)/kv_demo: kvline/kv_demo.c kvline/span.c kvline/span.h | $(B)
	$(CC) $(CFLAGS) kvline/kv_demo.c kvline/span.c -o $@

$(B)/test_kvline: kvline/test_kvline.c kvline/span.c kvline/span.h | $(B)
	$(CC) $(CFLAGS) -I$(UTEST) kvline/test_kvline.c kvline/span.c -o $@

run: all
	@for e in $(EXAMPLES); do \
		echo "--- $$e"; \
		if [ $$e = 04_layouts ]; then $(B)/$$e alpha beta || exit 1; \
		else $(B)/$$e || exit 1; fi; \
	done
	@echo "--- kv_demo"
	@$(B)/kv_demo

test: $(B)/test_kvline
	$(B)/test_kvline

# Optimised assembly for the restrict discussion. -O2 so the difference is visible.
asm: | $(B)
	$(CC) $(CSTD) -O2 -S -fno-asynchronous-unwind-tables 08_restrict.c -o $(B)/08_restrict.s
	@echo "wrote $(B)/08_restrict.s"

# --- deliberately broken programs ------------------------------------------------------
# -O0 keeps every object in memory where the sanitizer can see it. Warnings stay on but
# are not errors: several of these bugs are also diagnosed at compile time, and seeing
# that warning is part of the lesson.
BUG_CFLAGS := $(CSTD) -Wall -Wextra -O0 -g $(SANFLAGS)

bugs: $(BUG_BINS)

$(B)/bugs/%: bugs/%.c | $(B)/bugs
	$(CC) $(BUG_CFLAGS) $< -o $@

# Each program is expected to be stopped by the sanitizer (non-zero exit); the loop keeps
# going so that all reports are shown. detect_stack_use_after_return=1 is the default in
# recent toolchains and is set explicitly for older ones.
run-bugs: bugs
	@for b in $(BUGS); do \
		echo; echo "=================== $$b"; \
		ASAN_OPTIONS=detect_stack_use_after_return=1 $(B)/bugs/$$b; \
		echo "[exit status $$?]"; \
	done; true

# An overflow from one struct member into the next: silent under ASan alone, reported
# by UBSan's bounds check.
run-blindspot: | $(B)/bugs
	$(CC) $(CSTD) -O0 -g -fsanitize=address bugs/bug_intra_object.c -o $(B)/bugs/intra_asan
	$(CC) $(CSTD) -O0 -g -fsanitize=address,undefined bugs/bug_intra_object.c -o $(B)/bugs/intra_asan_ubsan
	@echo "--- AddressSanitizer only:"; $(B)/bugs/intra_asan; echo "[exit status $$?]"
	@echo "--- AddressSanitizer + UndefinedBehaviorSanitizer:"; $(B)/bugs/intra_asan_ubsan; echo "[exit status $$?]"

clean:
	rm -rf $(B)
