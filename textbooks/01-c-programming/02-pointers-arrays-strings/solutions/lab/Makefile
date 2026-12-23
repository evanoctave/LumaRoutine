# Reference solution for Lab 1.02. It reuses the lab's header, tests and build rules and
# substitutes this directory's strkit.c, so "passes" means passes the same tests the
# learner runs.
#
#   make test          make SAN=1 test          make CC=clang test          make clean

LAB := ../../lab

.PHONY: all test clean

all test:
	$(MAKE) -f $(LAB)/Makefile $@ SRC=strkit.c INC=$(LAB) TESTS=$(LAB)/tests/test_strkit.c \
		UTEST=../../../../../reusable-libraries/c/test-framework B=build

clean:
	rm -rf build
