# Examples for tb-1-07-undefined-behavior-and-integer-rules.
#   make             build everything that is well defined
#   make run         build and run the demos
#   make test        run the tests of safe_math.h and the fixed parser
#   make SAN=1 ...   same targets with AddressSanitizer + UBSan
#
# The targets below build DELIBERATELY broken code; none is part of `all`:
#   make ub          each ub_*.c at -O0 and -O2 (results vary by compiler!)
#   make ubsan       the same files under UndefinedBehaviorSanitizer
#   make asm         optimised assembly of the ub_*.c functions, in build/
#   make exploit     drive the vulnerable parser under AddressSanitizer
#   make warnings    show what the compiler says about buggy files
#   make bugs        run bug_conversions.c
#   make c23         C23 <stdckdint.h> demo (clang 18+ or gcc 14+)
CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O2
ifdef SAN
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BUILD := build/$(notdir $(CC))$(if $(SAN),-san)
BROKEN := -std=c11 -Wall -Wextra

DEMOS := integer_rules eval_order type_punning safe_math_demo worked_example
TESTS := test_safe_math test_msg
BINS := $(addprefix $(BUILD)/,$(DEMOS) $(TESTS))
UB := ub_signed_overflow ub_null_check ub_uninit ub_out_of_bounds \
      ub_strict_alias ub_shift ub_unsequenced

all: $(BINS)

$(BUILD):
	mkdir -p $@

$(BUILD)/worked_example: worked_example.c msg.c msg.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ worked_example.c msg.c

$(BUILD)/test_msg: test_msg.c msg.c msg.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ test_msg.c msg.c

$(BUILD)/%: %.c safe_math.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

run: all
	@set -e; for p in $(DEMOS); do echo "== $$p"; $(BUILD)/$$p; done

test: $(addprefix $(BUILD)/,$(TESTS))
	@set -e; for p in $(TESTS); do $(BUILD)/$$p; done

# DELIBERATE UNDEFINED BEHAVIOUR. A crash is one of the possible results.
ub: | $(BUILD)
	@for p in $(UB); do for o in O0 O2; do \
	  $(CC) -std=c11 -w -$$o -o $(BUILD)/$$p-$$o $$p.c || exit 1; \
	  echo "== $$p -$$o"; $(BUILD)/$$p-$$o || echo "(exit status $$?)"; \
	done; done

ubsan: | $(BUILD)
	@for p in $(UB); do \
	  $(CC) $(BROKEN) -w -g -O0 -fsanitize=undefined -o $(BUILD)/$$p-ubsan $$p.c || exit 1; \
	  echo "== $$p"; $(BUILD)/$$p-ubsan || echo "(exit status $$?)"; \
	done

asm: | $(BUILD)
	@for p in $(UB); do $(CC) -std=c11 -w -O2 -S -o $(BUILD)/$$p.s $$p.c || exit 1; done
	@echo "assembly written to $(BUILD)/*.s"

# DELIBERATE MEMORY ERRORS: both runs are expected to be stopped by ASan.
exploit: msg_exploit.c msg_vuln.c msg.h | $(BUILD)
	$(CC) $(BROKEN) -w -g -O0 -fsanitize=address,undefined -o $(BUILD)/msg_exploit msg_exploit.c msg_vuln.c
	-$(BUILD)/msg_exploit 1
	-$(BUILD)/msg_exploit 2

warnings: | $(BUILD)
	-$(CC) $(BROKEN) -Wconversion -O2 -c -o $(BUILD)/bug_conversions.o bug_conversions.c
	-$(CC) $(BROKEN) -Wconversion -O2 -c -o $(BUILD)/msg_vuln.o msg_vuln.c
	-$(CC) $(BROKEN) -O2 -c -o $(BUILD)/ub_uninit.o ub_uninit.c
	-$(CC) $(BROKEN) -O2 -c -o $(BUILD)/ub_unsequenced.o ub_unsequenced.c

bugs: bug_conversions.c | $(BUILD)
	$(CC) -std=c11 -w -O2 -o $(BUILD)/bug_conversions $<
	$(BUILD)/bug_conversions

c23: ckd_demo.c | $(BUILD)
	$(CC) -std=c2x -Wall -Wextra -Werror -o $(BUILD)/ckd_demo $<
	$(BUILD)/ckd_demo

clean:
	rm -rf build

.PHONY: all run test ub ubsan asm exploit warnings bugs c23 clean
