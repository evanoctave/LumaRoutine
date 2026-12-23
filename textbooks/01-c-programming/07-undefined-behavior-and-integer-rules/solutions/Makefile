# Solution sources for the exercises:  make test   (make SAN=1 test)
CC ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes -O2
ifdef SAN
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif
BUILD := build/$(notdir $(CC))$(if $(SAN),-san)

all: $(BUILD)/exercise_solutions

$(BUILD)/exercise_solutions: exercise_solutions.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ $<

run test: all
	$(BUILD)/exercise_solutions

clean:
	rm -rf build

.PHONY: all run test clean
