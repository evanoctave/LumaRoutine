# examples/battmon/Makefile - the same build as Makefile.v1, written the way projects do it:
# variables for policy, one pattern rule for all objects, outputs kept out of the source tree.
#
#   make             build build/battmon
#   make run         build, then feed samples.txt to the program
#   make test        build, run, and compare standard output with expected.txt
#   make stages      stop the pipeline after every stage and inspect the results
#   make arm         cross-compile adc_scale.c for a Cortex-M4 (needs arm-none-eabi-gcc)
#   make clean       delete everything make created
#   make SAN=1 ...   same targets, instrumented with AddressSanitizer + UBSan (own build dir)
#   make CC=clang    use another compiler; CC is a built-in make variable that defaults to cc

CSTD     := -std=c11
WARNINGS := -Wall -Wextra -Wpedantic -Werror
CFLAGS   := $(CSTD) $(WARNINGS) -Og -g
LDFLAGS  :=
BUILD    := build

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
BUILD   := build-san
endif

SRCS := main.c adc_scale.c
OBJS := $(SRCS:%.c=$(BUILD)/%.o)

# These names are commands, not files. Without .PHONY a file called "clean" would stop
# "make clean" from ever running.
.PHONY: all run test stages arm clean

all: $(BUILD)/battmon

# Link: $^ = all prerequisites, $@ = the target.
$(BUILD)/battmon: $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

# Compile: one pattern rule covers every object. $< = the first prerequisite (the .c file).
# adc_scale.h is listed because both sources include it: edit the header, both recompile.
$(BUILD)/%.o: %.c adc_scale.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	./$(BUILD)/battmon < samples.txt

test: all
	./$(BUILD)/battmon < samples.txt 2>/dev/null > $(BUILD)/actual.txt
	diff expected.txt $(BUILD)/actual.txt
	@echo "battmon: output matches expected.txt"

# One stage at a time. -O0 keeps the generated code close to the source so it can be read.
S := $(BUILD)/stages
stages:
	@mkdir -p $(S)
	$(CC) $(CSTD) $(WARNINGS) -E main.c -o $(S)/main.i
	$(CC) $(CSTD) $(WARNINGS) -O0 -S $(S)/main.i -o $(S)/main.s
	$(CC) -c $(S)/main.s -o $(S)/main.o
	$(CC) $(CSTD) $(WARNINGS) -O0 -c adc_scale.c -o $(S)/adc_scale.o
	$(CC) $(S)/main.o $(S)/adc_scale.o -o $(S)/battmon
	wc -l main.c $(S)/main.i
	nm $(S)/main.o
	nm $(S)/adc_scale.o
	size $(S)/main.o $(S)/adc_scale.o $(S)/battmon

# The same source for a different machine: only the compiler changes. Compile-only (-c), so
# no startup code, C library or linker script is needed yet (chapter 4.02 adds those).
ARM_CC := arm-none-eabi-gcc
arm:
	@if command -v $(ARM_CC) >/dev/null 2>&1; then \
	    mkdir -p build/arm && \
	    echo "$(ARM_CC) -mcpu=cortex-m4 -mthumb $(CSTD) $(WARNINGS) -Os -c adc_scale.c" && \
	    $(ARM_CC) -mcpu=cortex-m4 -mthumb $(CSTD) $(WARNINGS) -Os -c adc_scale.c \
	        -o build/arm/adc_scale.o && \
	    arm-none-eabi-size build/arm/adc_scale.o && \
	    arm-none-eabi-nm build/arm/adc_scale.o; \
	else \
	    echo "arm: $(ARM_CC) not found on PATH, skipped"; \
	fi

clean:
	rm -rf build build-san
	rm -f battmon-v1 main.o adc_scale.o
