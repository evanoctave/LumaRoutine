# Chapter 1.04 lab - fixed-block memory pool
#
#   make             build the test program
#   make test        run the tests and the "no heap" check; exit status != 0 on failure
#   make SAN=1 test  the same under AddressSanitizer + UndefinedBehaviorSanitizer
#   make CC=clang    use another compiler
#   make clean
#
# SRC and BUILD select the implementation under test and where its outputs go (the
# reference solution's Makefile sets both).

CC      ?= cc
SAN     ?= 0
SRC     ?= pool.c
UTEST   ?= ../../../../reusable-libraries/c/test-framework
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
CFLAGS  := -std=c11 $(WARN) -O1 -g -I. -I$(UTEST)
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
BUILD   ?= build/$(notdir $(CC))-san
else
BUILD   ?= build/$(notdir $(CC))
endif

.PHONY: all test check-no-heap clean

all: $(BUILD)/test_pool

$(BUILD)/pool.o: $(SRC) pool.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/test_pool: test_pool.c $(BUILD)/pool.o pool.h
	$(CC) $(CFLAGS) test_pool.c $(BUILD)/pool.o $(LDFLAGS) -o $@

# A pool that calls malloc has missed the point. `nm -u` lists the symbols the object file
# needs from elsewhere; macOS prefixes C symbols with an underscore, hence `_?`.
check-no-heap: $(BUILD)/pool.o
	@if nm -u $(BUILD)/pool.o | grep -E '(^|[^A-Za-z_])_?(malloc|calloc|realloc|free)$$' ; then \
	    echo "FAIL: the pool must not use the C heap (symbols above)"; exit 1; \
	else \
	    echo "ok: pool.o does not reference malloc/calloc/realloc/free"; \
	fi

test: $(BUILD)/test_pool check-no-heap
	$(BUILD)/test_pool

clean:
	rm -rf build
