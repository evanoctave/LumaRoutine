# Examples for tb-1-06-bit-manipulation.
#   make          build everything that is well defined
#   make run      build and run the demos
#   make test     run the worked-example tests
#   make ub       build and run the deliberately undefined shifts under UBSan
#   make SAN=1 …  same targets with AddressSanitizer + UBSan
CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O2
ifdef SAN
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BUILD := build/$(notdir $(CC))$(if $(SAN),-san)

DEMOS := worked_example promotion_demo tricks_demo wire_format fixed_point crc_demo
BINS := $(addprefix $(BUILD)/,$(DEMOS) test_worked)
HDRS := bittricks.h fieldlib.h bitmap.h

all: $(BINS)

$(BUILD):
	mkdir -p $@

$(BUILD)/worked_example: worked_example.c fieldlib.c bitmap.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ worked_example.c fieldlib.c bitmap.c

$(BUILD)/test_worked: test_worked.c fieldlib.c bitmap.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ test_worked.c fieldlib.c bitmap.c

$(BUILD)/%: %.c $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

run: all
	@set -e; for p in $(DEMOS); do echo "== $$p"; $(BUILD)/$$p; done

test: $(BUILD)/test_worked
	$(BUILD)/test_worked

# DELIBERATE UNDEFINED BEHAVIOUR: not part of `all`, `run` or `test`.
ub: ub_demo_shifts.c | $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -O0 -g -fsanitize=undefined -o $(BUILD)/ub_demo_shifts $<
	$(BUILD)/ub_demo_shifts 32 31 -1

clean:
	rm -rf build

.PHONY: all run test ub clean
