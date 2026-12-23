# Solution sources for the exercises of chapter 1.02.
#
#   make          build everything into build/
#   make test     build and run; each program prints PASS and exits 0 (ex02 just prints)
#   make SAN=1 test      make CC=clang test      make clean
#
# The reference solution of the lab has its own Makefile in lab/.

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
OPT     ?= -O1 -g
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
endif
CFLAGS  := $(CSTD) $(WARN) $(OPT) $(SANFLAGS)
B       := build

PROGS := ex02_predict ex04_declarations ex05_log_path ex06_memmove ex07_hex_encode \
         ex10_parse_hms ex12_average
BINS  := $(addprefix $(B)/,$(PROGS))

.PHONY: all test clean

all: $(BINS)

$(B):
	mkdir -p $@

# ex05/ex07/ex10 define their functions with external linkage and no header (they are
# single-file answers), so -Wmissing-prototypes is deliberately not enabled.
$(B)/%: %.c | $(B)
	$(CC) $(CFLAGS) $< -o $@

test: all
	@for p in $(PROGS); do echo "--- $$p"; $(B)/$$p || exit 1; done

clean:
	rm -rf $(B)
