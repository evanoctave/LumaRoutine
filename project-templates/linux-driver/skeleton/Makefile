# Build tree of the target kernel. Default: the running kernel.
KDIR ?= /lib/modules/$(shell uname -r)/build
NAME := {{project_slug}}
BUILD ?= build$(if $(filter 1,$(SAN)),/san)

# Not called CFLAGS: variables given on the command line also reach Kbuild.
USER_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -g -D_DEFAULT_SOURCE -Iinclude
ifeq ($(SAN),1)
USER_CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
ifneq ($(CROSS_COMPILE),)
ifeq ($(origin CC),default)
CC := $(CROSS_COMPILE)gcc
endif
endif

TOOL := $(BUILD)/$(NAME)-test
UNIT := $(BUILD)/test_logic
KFILES := src/chardev.c include/chardev_logic.h include/$(NAME)_ioctl.h

.PHONY: all modules tools test clean format format-check lint checkpatch check-kdir

all: modules tools

check-kdir:
	@test -f $(KDIR)/Makefile || { \
	  echo "No kernel build tree at KDIR=$(KDIR). Install the headers or set KDIR."; exit 1; }

modules: check-kdir
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

tools: $(TOOL)

$(TOOL): user/device_test.c include/$(NAME)_ioctl.h
	@mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) $< -o $@

$(UNIT): tests/test_logic.c include/chardev_logic.h tests/vendor/utest.h
	@mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -isystem tests/vendor $< -o $@

# Host unit tests only. Nothing here loads the module; see docs/testing-in-a-vm.md.
test: $(UNIT)
	$(EXE_RUNNER) $(UNIT)

clean:
	@if [ -f $(KDIR)/Makefile ]; then $(MAKE) -C $(KDIR) M=$(CURDIR) clean; fi
	rm -rf build

format:
	clang-format -i $(KFILES) user/*.c tests/*.c

format-check:
	clang-format --dry-run --Werror $(KFILES) user/*.c tests/*.c

# Kernel code is checked by checkpatch and compiler warnings (make modules W=1).
lint:
	cppcheck --std=c11 --enable=warning,style,portability --error-exitcode=1 \
	  --suppress=missingIncludeSystem -Iinclude user

checkpatch: check-kdir
	$(KDIR)/scripts/checkpatch.pl --no-tree --strict --terse -f $(KFILES)
