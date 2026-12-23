# Lab 4.03 -- field helpers and a flag clear you can prove (host build, C11)
#
#   make          build the test program
#   make test     run the acceptance tests + the "must not compile" check (exit != 0 on failure)
#   make clean
#   make CC=clang          another compiler
#   make SAN=1 test        AddressSanitizer + UndefinedBehaviorSanitizer
#
# Edit only: evc_regs.h, regfield.h, evc.c. Builds on Linux and macOS.

CC     ?= cc
BUILD  := build
# The unit-test header lives in the repository; this finds it from lab/ and from solutions/lab/.
UTEST  ?= $(firstword $(wildcard ../../../../reusable-libraries/c/test-framework \
                                 ../../../../../reusable-libraries/c/test-framework))

WARN   := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS := -std=c11 -O1 -g $(WARN)
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
endif

SRCS := tests/test_lab.c evc.c regsim.c
HDRS := bus.h regsim.h evc.h evc_regs.h regfield.h

.PHONY: all test unit-test negative-test clean
all: $(BUILD)/test_lab

$(BUILD)/test_lab: $(SRCS) $(HDRS)
	@test -n "$(UTEST)" || { echo "utest.h not found: pass UTEST=<dir containing utest.h>"; exit 1; }
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DBUS_SIM -I. -I$(UTEST) $(SRCS) -o $@

# Both checks always run; the target fails if either failed.
test: all
	@status=0; \
	 ./$(BUILD)/test_lab || status=1; \
	 $(MAKE) --no-print-directory negative-test || status=1; \
	 if [ $$status -eq 0 ]; then echo "LAB PASSED"; else echo "LAB NOT PASSED YET"; fi; \
	 exit $$status

unit-test: all
	./$(BUILD)/test_lab

# EVC_CAPT is read-only: code that assigns to it has to be rejected at compile time.
negative-test:
	@mkdir -p $(BUILD)
	@if $(CC) $(CFLAGS) -I. -c tests/must_not_compile.c -o $(BUILD)/must_not_compile.o 2>/dev/null; then \
	   echo "FAIL: tests/must_not_compile.c compiled -- EVC_CAPT can be written by driver code"; exit 1; \
	 else \
	   echo "ok: the compiler rejects a write to EVC_CAPT"; \
	 fi

clean:
	rm -rf $(BUILD)
