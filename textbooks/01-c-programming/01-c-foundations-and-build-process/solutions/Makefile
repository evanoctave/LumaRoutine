# solutions/Makefile - builds and runs every solution source of chapter 1.01.
#
#   make             build all solution programs into build/
#   make run         build, then run them and show the tool output the answers quote
#   make test        build, run, and check the results (exit status 0 only if all pass);
#                    also runs the tests of sensor_project/ and of the lab solution in lab/
#   make arm-check   compile ex03 for Cortex-M4 to prove the ILP32 answers (needs
#                    arm-none-eabi-gcc; skipped with a message if it is missing)
#   make clean       delete everything make created
#   make SAN=1 ...   AddressSanitizer + UndefinedBehaviorSanitizer build in build-san/
#   make CC=clang    use another compiler
#
# SPOILERS: this directory contains the answers to exercises.md and lab.md.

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

PROGS := ex03_types ex05_fixedpoint ex06_fixed ex07_print_base ex11_port
BINS  := $(PROGS:%=$(BUILD)/%)
EX04  := $(BUILD)/ex04/main.o $(BUILD)/ex04/uart.o $(BUILD)/ex04/log.o

.PHONY: all run test arm-check clean

all: $(BINS) $(BUILD)/ex02_predict $(BUILD)/ex12_sections.o $(EX04)

$(BUILD)/%: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) $< -o $@

# Exercise 2 is printed with two deliberate precedence traps; -Wno-parentheses lets this one
# file through the strict flag set so that its real output can be shown.
$(BUILD)/ex02_predict: ex02_predict.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Wno-parentheses $(LDFLAGS) $< -o $@

# Exercise 12 has no main: it is compiled only, without optimisation or debug info so that
# the section sizes are easy to account for, then inspected with nm and size.
$(BUILD)/ex12_sections.o: ex12_sections.c
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARNINGS) -O0 -c $< -o $@

# Exercise 4: three objects that each compile cleanly and must fail to link together.
$(BUILD)/ex04/%.o: ex04/%.c
	@mkdir -p $(BUILD)/ex04
	$(CC) $(CSTD) $(WARNINGS) -O0 -c $< -o $@

EX06_INPUT := 'probe7 4\n100 -200 300 7\n'

run: all
	@echo "=== exercise 2"; $(BUILD)/ex02_predict
	@echo "=== exercise 3"; $(BUILD)/ex03_types
	@echo "=== exercise 4 (nm of each object, then the failing link)"
	@for o in main uart log; do echo "$$o.o:"; nm $(BUILD)/ex04/$$o.o; done
	-$(CC) $(LDFLAGS) $(EX04) -o $(BUILD)/ex04/app
	@echo "=== exercise 5"; $(BUILD)/ex05_fixedpoint
	@echo "=== exercise 6"; printf $(EX06_INPUT) | $(BUILD)/ex06_fixed
	@echo "=== exercise 7"; $(BUILD)/ex07_print_base
	@echo "=== exercise 8"; sh ex08/decisions.sh
	@echo "=== exercise 11"; $(BUILD)/ex11_port
	@echo "=== exercise 12"; nm $(BUILD)/ex12_sections.o; size $(BUILD)/ex12_sections.o

test: all
	@test "$$($(BUILD)/ex02_predict | tr '\n' ';')" = "0 8 0 1 2 6;3 -3 -1;" \
	    || { echo "FAIL ex02"; exit 1; }; echo "ok   ex02 (output as predicted)"
	@$(BUILD)/ex03_types > /dev/null || { echo "FAIL ex03"; exit 1; }; echo "ok   ex03 (runs)"
	@if $(CC) $(LDFLAGS) $(EX04) -o $(BUILD)/ex04/app 2> $(BUILD)/ex04/link.log; then \
	    echo "FAIL ex04 (link unexpectedly succeeded)"; exit 1; fi; \
	    grep -q 'tx_count' $(BUILD)/ex04/link.log && grep -q 'ring_put' $(BUILD)/ex04/link.log \
	    || { echo "FAIL ex04 (expected both link errors)"; exit 1; }; \
	    echo "ok   ex04 (link fails on tx_count and ring_put)"
	@$(BUILD)/ex05_fixedpoint > /dev/null || { echo "FAIL ex05"; exit 1; }; \
	    echo "ok   ex05 (self-test passed)"
	@printf $(EX06_INPUT) | $(BUILD)/ex06_fixed | grep -q 'probe7: 4 samples, total 207, mean 51.75' \
	    || { echo "FAIL ex06"; exit 1; }; echo "ok   ex06 (statistics correct)"
	@$(BUILD)/ex07_print_base | grep -q 'base 16: DEADBEEF | DEADBEEF' \
	    || { echo "FAIL ex07"; exit 1; }; echo "ok   ex07 (recursive and iterative agree)"
	@test "$$($(BUILD)/ex11_port)" = "30 10.5" || { echo "FAIL ex11"; exit 1; }; \
	    echo "ok   ex11 (same output as the C++ original)"
	@$(MAKE) -C sensor_project test
	@$(MAKE) -C lab test
	@echo "solutions: all checks passed"

arm-check:
	@if command -v arm-none-eabi-gcc >/dev/null 2>&1; then \
	    mkdir -p $(BUILD) && \
	    arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb $(CSTD) $(WARNINGS) -DEXPECT_ILP32 \
	        -c ex03_types.c -o $(BUILD)/ex03_types.arm.o && \
	    echo "arm-check: ILP32 answers of exercise 3 hold for arm-none-eabi-gcc"; \
	else \
	    echo "arm-check: arm-none-eabi-gcc not found on PATH, skipped"; \
	fi

clean:
	rm -rf build build-san
	$(MAKE) -C sensor_project clean
	$(MAKE) -C lab clean
