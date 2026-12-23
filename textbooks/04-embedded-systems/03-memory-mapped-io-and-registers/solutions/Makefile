# Solutions for chapter 4.03 -- compiled solution sources (host, C11)
#   make / make test    build and run every solution program (exit != 0 on failure)
#   make lab-test       run the lab reference solution's tests
#   make clean          make CC=clang, make SAN=1 are supported
CC     ?= cc
ROOT   := ../../../..
UTEST  := $(ROOT)/reusable-libraries/c/test-framework
BUILD  := build
WARN   := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS := -std=c11 -O1 -g $(WARN)
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
endif

PROGS := ex02_access_algebra ex05_reg_slots ex07_locked_modify ex10_reserved_guard
BINS  := $(addprefix $(BUILD)/,$(PROGS))

.PHONY: all test lab-test clean
all: $(BINS)

$(BUILD)/%: %.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -I$(UTEST) $< -o $@

test: all
	@for p in $(BINS); do echo "== $$p"; ./$$p || exit 1; done

lab-test:
	$(MAKE) -C lab test

clean:
	rm -rf $(BUILD)
	$(MAKE) -C lab clean
