# Chapter 1.04 - solution sources for the exercises (the lab solution is in lab/).
#
#   make              build every solution program
#   make test         run the ones that are tests; exit status != 0 on any failure
#   make SAN=1 test   the same under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang     use another compiler
#   make run-ex02     run the predict-the-output program (reads an uninitialised value)
#   make run-ex03     print the first-fit trace of exercise 3
#   make ex07-report  build the deliberately broken exercise-7 program with ASan and run it
#   make clean

CC      ?= cc
SAN     ?= 0
EX      := ../examples
UTEST   := ../../../../reusable-libraries/c/test-framework
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS  := -std=c11 $(WARN) -O1 -g -I$(EX) -I$(UTEST)
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
BUILD   := build/$(notdir $(CC))-san
else
BUILD   := build/$(notdir $(CC))
endif

TESTS := ex04_slurp_fixed ex05_str_join ex08_aligned_malloc ex09_ff_realloc ex11_dbg_alloc
PROGS := $(TESTS) ex02_predict_uninit ex03_trace

.PHONY: all test run-ex02 run-ex03 ex07-report clean

all: $(addprefix $(BUILD)/,$(PROGS))

$(BUILD)/ex02_predict_uninit: ex02_predict_uninit.c
$(BUILD)/ex03_trace: ex03_trace.c $(EX)/ffalloc.c $(EX)/ffalloc.h
$(BUILD)/ex04_slurp_fixed: ex04_slurp_fixed.c $(EX)/cnt_alloc.c $(EX)/cnt_alloc.h
$(BUILD)/ex05_str_join: ex05_str_join.c $(EX)/cnt_alloc.c $(EX)/cnt_alloc.h
$(BUILD)/ex08_aligned_malloc: ex08_aligned_malloc.c $(EX)/cnt_alloc.c $(EX)/cnt_alloc.h
# ex09 includes ../examples/ffalloc.c textually; it is listed order-only so that it is not
# handed to the compiler a second time (which would define every function twice).
$(BUILD)/ex09_ff_realloc: ex09_ff_realloc.c | $(EX)/ffalloc.c
$(BUILD)/ex11_dbg_alloc: ex11_dbg_alloc.c

$(addprefix $(BUILD)/,$(PROGS)):
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

test: $(addprefix $(BUILD)/,$(TESTS)) $(BUILD)/ex03_trace
	@status=0; for t in $(TESTS); do \
	    echo "== $$t"; ./$(BUILD)/$$t || status=1; \
	done; \
	echo "== ex03_trace"; ./$(BUILD)/ex03_trace >/dev/null || status=1; \
	exit $$status

run-ex02: $(BUILD)/ex02_predict_uninit
	./$<

run-ex03: $(BUILD)/ex03_trace
	./$<

# Deliberately broken: built at -O0 with AddressSanitizer; the abort is the expected result.
ex07-report: ex07_report_source_buggy.c
	@mkdir -p build/bugs
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g -fno-omit-frame-pointer \
	    -fdebug-prefix-map=$(CURDIR)=. -fsanitize=address $< -o build/bugs/ex07_report
	-./build/bugs/ex07_report

clean:
	rm -rf build
	$(MAKE) -C lab clean
