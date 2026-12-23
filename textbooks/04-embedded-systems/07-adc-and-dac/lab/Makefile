# Lab for tb-4-07. `make test` must pass when your pipeline.c is complete.
# make CC=clang and make SAN=1 are supported.
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 -g
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
PIPELINE ?= pipeline.c

all: test_pipeline

# The simulator stands in for physics and is built without -Wconversion.
sim_sensor.o: sim_sensor.c sim_sensor.h
	$(CC) $(filter-out -Wconversion,$(CFLAGS)) -c -o $@ $<

test_pipeline: test_pipeline.c $(PIPELINE) sim_sensor.o pipeline.h FORCE
	$(CC) $(CFLAGS) -I. -o $@ test_pipeline.c $(PIPELINE) sim_sensor.o -lm

nofloat:
	@if grep -nwE 'float|double' $(PIPELINE); then \
		echo "FAIL: $(PIPELINE) must not mention those types"; exit 1; fi

test: nofloat test_pipeline
	./test_pipeline

clean:
	rm -f test_pipeline *.o
	rm -rf *.dSYM

FORCE:
.PHONY: all test nofloat clean FORCE
