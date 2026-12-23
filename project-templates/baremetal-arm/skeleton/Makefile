# Targets: all (default), run, test, test-host, test-qemu, size, bin, gdb-server, gdb,
#          analyze, format, format-check, clean.   Variables: CONFIG=debug|release,
#          SEMIHOSTING=1|0, SAN=1 (sanitizers for host tests).
TARGET      := {{project_slug}}
CONFIG      ?= debug
SEMIHOSTING ?= 1
CROSS       ?= arm-none-eabi-
HOSTCC      ?= cc
QEMU        ?= qemu-system-arm
GDB         ?= gdb-multiarch
GDB_PORT    ?= 1234

ifeq ($(CONFIG),debug)
OPT := -Og
else ifeq ($(CONFIG),release)
OPT := -O2
else
$(error CONFIG must be debug or release)
endif

BUILD := build/$(CONFIG)
ifeq ($(SEMIHOSTING),0)
BUILD := $(BUILD)-nosemihosting
endif
ELF := $(BUILD)/$(TARGET).elf

WARN := -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
# -fno-tree-loop-distribute-patterns: with -nostdlib there is no memcpy/memset, so GCC must not
# turn the startup copy loops into calls to them.
CFLAGS  := -mcpu=cortex-m4 -mthumb $(WARN) $(OPT) -g3 -ffreestanding \
           -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -MMD -MP -Isrc \
           -DUSE_SEMIHOSTING=$(SEMIHOSTING)
LDFLAGS := -nostdlib -T linker/cortex-m4.ld -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

SRCS := src/startup.c src/main.c src/uart.c src/format.c
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)

QEMU_FLAGS = -M mps2-an386 -display none -monitor none -serial stdio \
             -semihosting-config enable=on,target=native -kernel $(ELF)

HOST_CFLAGS := $(WARN) -g -Isrc
HOST_BUILD  := build/host
ifeq ($(SAN),1)
HOST_CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
HOST_BUILD  := build/host-san
endif

.PHONY: all run test test-host test-qemu size bin gdb-server gdb analyze format format-check clean
all: $(ELF)

$(BUILD)/%.o: src/%.c Makefile
	@mkdir -p $(BUILD)
	$(CROSS)gcc $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) linker/cortex-m4.ld
	$(CROSS)gcc $(CFLAGS) $(OBJS) $(LDFLAGS) -lgcc -o $@

-include $(OBJS:.o=.d)

# Quit QEMU with Ctrl-A then X if the firmware does not exit by itself.
run: all
	$(QEMU) $(QEMU_FLAGS)

test: test-host test-qemu

test-host: $(HOST_BUILD)/test_format
	./$<

$(HOST_BUILD)/test_format: tests/test_format.c src/format.c src/format.h Makefile
	@mkdir -p $(HOST_BUILD)
	$(HOSTCC) $(HOST_CFLAGS) tests/test_format.c src/format.c -o $@

# Needs semihosting, which is how the firmware reports its exit status.
test-qemu: all
	bash tests/check_output.sh tests/expected_output.txt $(QEMU) $(QEMU_FLAGS)

size: all
	$(CROSS)size $(ELF)

bin: all
	$(CROSS)objcopy -O binary $(ELF) $(BUILD)/$(TARGET).bin
	$(CROSS)objcopy -O ihex $(ELF) $(BUILD)/$(TARGET).hex

# Terminal 1: QEMU halted at reset. Terminal 2: make gdb
gdb-server: all
	$(QEMU) $(QEMU_FLAGS) -S -gdb tcp:127.0.0.1:$(GDB_PORT)

gdb: all
	$(GDB) $(ELF) -ex 'target remote 127.0.0.1:$(GDB_PORT)' -x debug/session.gdb

analyze:
	cppcheck --error-exitcode=1 --std=c11 --enable=warning,style,portability \
	    --suppress=missingIncludeSystem --inline-suppr --quiet -Isrc src tests

FORMAT_FILES := $(wildcard src/*.[ch] tests/*.c)
format:
	clang-format -i $(FORMAT_FILES)
format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	rm -rf build
