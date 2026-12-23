# Kiln controller command link -- host build of the decoder, the link and their tests.
#
#   make            build everything into build/
#   make run        replay a firing on a quiet line, then on a noisy one (shows the symptom)
#   make test       run the tests; exit status 0 only when every check passes
#   make SAN=1 ...  same, built with AddressSanitizer + UBSan (investigation aid)
#   make clean

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
OPT     ?= -O0 -g
CFLAGS  := $(CSTD) $(WARN) $(OPT) -Iinclude -Ikit
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD := build
LIB   := src/cmd.c src/link.c kit/memtrack.c
HDRS  := $(wildcard include/*.h kit/*.h tests/*.h)

.PHONY: all run test clean

all: $(BUILD)/test_link $(BUILD)/firing_sim

$(BUILD)/test_link: tests/test_link.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Itests -o $@ tests/test_link.c $(LIB) $(LDFLAGS)

$(BUILD)/firing_sim: tools/firing_sim.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tools/firing_sim.c $(LIB) $(LDFLAGS)

run: $(BUILD)/firing_sim
	@echo "--- bench: quiet line ---------------------------------------------"
	$(BUILD)/firing_sim 30 0
	@echo "--- plant: elements switching, about 1 line in 200 damaged --------"
	$(BUILD)/firing_sim 30 50 || echo "(firing_sim exit status $$?)"

test: $(BUILD)/test_link
	$(BUILD)/test_link

clean:
	rm -rf $(BUILD)
