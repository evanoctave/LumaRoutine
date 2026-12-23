# Reference solution for the chapter 1.04 lab. It reuses the lab's own Makefile, header and
# tests, so the solution is judged by exactly the tests the learner runs.
#
#   make test        run the lab tests against this directory's pool.c
#   make SAN=1 test  the same under AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean

LAB := ../../lab
SAN ?= 0
SUB := $(notdir $(CC))$(if $(filter 1,$(SAN)),-san)

.PHONY: all test clean

all test:
	$(MAKE) -C $(LAB) $@ SRC=$(CURDIR)/pool.c BUILD=$(CURDIR)/build/$(SUB) SAN=$(SAN) CC=$(CC)

clean:
	rm -rf build
