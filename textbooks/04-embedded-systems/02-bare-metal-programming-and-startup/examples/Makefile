# Chapter 4.02 examples - top level.
#
#   make            build everything
#   make run        run the worked example (01-from-scratch) under QEMU and check its .bin
#   make test       run every example's self-check (QEMU for 01-03, host unit tests for 04)
#   make clean
#   make CC=clang / make SAN=1    apply to the host C code in 04-image-check
#
# 05-broken-startup is the starter for exercise 6: it fails on purpose and is NOT part of
# `make test`. Directories 01-03 and 05 need arm-none-eabi-gcc and qemu-system-arm; without them
# those steps are skipped with a note and the host-only tests still run.

CROSS_DIRS := 01-from-scratch 02-freestanding 03-newlib
HOST_DIRS  := 04-image-check
HAVE_CROSS := $(shell command -v arm-none-eabi-gcc >/dev/null 2>&1 && \
                      command -v qemu-system-arm >/dev/null 2>&1 && echo yes)

.PHONY: all run test clean
all:
ifeq ($(HAVE_CROSS),yes)
	@for d in $(CROSS_DIRS); do $(MAKE) --no-print-directory -C $$d all || exit 1; done
else
	@echo "arm-none-eabi-gcc or qemu-system-arm not found: skipping $(CROSS_DIRS)"
endif
	@for d in $(HOST_DIRS); do $(MAKE) --no-print-directory -C $$d all || exit 1; done

run:
ifeq ($(HAVE_CROSS),yes)
	@$(MAKE) --no-print-directory -C 01-from-scratch run
	@$(MAKE) --no-print-directory -C 04-image-check run
else
	@echo "arm-none-eabi-gcc or qemu-system-arm not found: nothing to run"
endif

test:
ifeq ($(HAVE_CROSS),yes)
	@for d in $(CROSS_DIRS); do echo "== $$d =="; $(MAKE) --no-print-directory -C $$d test || exit 1; done
	@echo "== 02-freestanding demos =="
	@$(MAKE) --no-print-directory -C 02-freestanding demo-missing-libc demo-missing-libgcc demo-fpu >/dev/null 2>&1 \
	    && echo "demos behaved as documented" || { echo "a 02-freestanding demo misbehaved"; exit 1; }
else
	@echo "arm-none-eabi-gcc or qemu-system-arm not found: skipping $(CROSS_DIRS)"
endif
	@for d in $(HOST_DIRS); do echo "== $$d =="; $(MAKE) --no-print-directory -C $$d test || exit 1; done
	@echo "ALL EXAMPLE TESTS PASSED"

clean:
	@for d in $(CROSS_DIRS) $(HOST_DIRS) 05-broken-startup; do $(MAKE) --no-print-directory -C $$d clean; done
