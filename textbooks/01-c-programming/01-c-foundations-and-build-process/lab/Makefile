# lab/Makefile - chapter 1.01 lab. You write the build rules; only the "test" rule is given.
#
# The requirements are in ../lab.md, Task 4. In short: "make" must build build/ttool from
# src/main.c and src/ticktime.c, with object files in build/, the strict flag set, correct
# incremental rebuilds, a phony "clean", and optional sanitizers with SAN=1.

.DEFAULT_GOAL := all

# TODO(lab): variables for the flags and the file lists.

# TODO(lab): the rules - all, the link rule, the compile rule(s), clean.
#            Recipe lines must start with a TAB character.

# ---- given: do not change ---------------------------------------------------------------
# Runs the self-check. CC is handed to the script so that "make test CC=clang" checks your
# code with clang.
.PHONY: test
test:
	@CC="$(CC)" sh tests/run_tests.sh
