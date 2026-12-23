# Cross-build for QEMU's mps2-an385 machine (Cortex-M3), plus host unit tests.
PROJECT := {{project_slug}}
CROSS   ?= arm-none-eabi-
CC_ARM  := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size
HOSTCC  ?= cc
QEMU    ?= qemu-system-arm
GDB     ?= gdb-multiarch
PYTHON  ?= python3

BUILD_TYPE ?= debug
BUILD      ?= build
# Test-only fault injection: MALLOC or STACK. Always use a separate BUILD directory with it.
FAULT      ?=

KERNEL := third_party/FreeRTOS-Kernel
PORT   := $(KERNEL)/portable/GCC/ARM_CM3

ifeq ($(BUILD_TYPE),release)
OPT := -O2 -g
else ifeq ($(BUILD_TYPE),debug)
OPT := -Og -g3
else
$(error BUILD_TYPE must be debug or release)
endif

ARCH     := -mcpu=cortex-m3 -mthumb
# -isystem: warnings inside kernel headers are not ours to fix.
CPPFLAGS := -Iinclude -isystem $(KERNEL)/include -isystem $(PORT) $(if $(FAULT),-DAPP_FAULT_$(FAULT))
CFLAGS   := $(ARCH) -std=c11 $(OPT) -ffreestanding -ffunction-sections -fdata-sections -MMD -MP
WARN     := -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
# newlib is linked only for memcpy/memset/strlen, which the kernel uses.
LDFLAGS  := $(ARCH) -T linker/mps2_an385.ld -nostartfiles --specs=nano.specs \
            -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(PROJECT).map

APP_SRC    := src/main.c src/hooks.c src/sequence.c src/board_mps2.c src/startup.c
KERNEL_SRC := $(addprefix $(KERNEL)/,tasks.c queue.c list.c portable/MemMang/heap_4.c) $(PORT)/port.c
APP_OBJ    := $(APP_SRC:%.c=$(BUILD)/obj/%.o)
KERNEL_OBJ := $(KERNEL_SRC:%.c=$(BUILD)/obj/%.o)
ELF        := $(BUILD)/$(PROJECT).elf

# -icount: virtual time follows executed instructions, not the host clock, so runs repeat.
QEMU_FLAGS := -machine mps2-an385 -display none -monitor none -serial stdio \
              -semihosting-config enable=on,target=native -icount shift=5

HOSTFLAGS := -std=c11 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes
ifeq ($(SAN),1)
HOSTFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif

.PHONY: all release run test host-test emu-test debug-server gdb lint format format-check clean

all: $(ELF) $(BUILD)/$(PROJECT).bin

release:
	$(MAKE) all BUILD=$(BUILD)/release BUILD_TYPE=release

# Check for the kernel before compiling anything, so a missing fetch gives a clear message.
$(APP_OBJ) $(KERNEL_OBJ): | $(KERNEL)/tasks.c

$(ELF): $(APP_OBJ) $(KERNEL_OBJ) linker/mps2_an385.ld
	$(CC_ARM) $(LDFLAGS) $(APP_OBJ) $(KERNEL_OBJ) -o $@
	$(SIZE) $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

$(APP_OBJ): $(BUILD)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC_ARM) $(CPPFLAGS) $(CFLAGS) $(WARN) -c $< -o $@

# Third-party code is built with fewer warnings and without -Werror.
$(KERNEL_OBJ): $(BUILD)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC_ARM) $(CPPFLAGS) $(CFLAGS) -Wall -c $< -o $@

$(KERNEL)/%.c:
	@echo "FreeRTOS kernel is missing: run  bash scripts/fetch_freertos.sh" >&2; exit 1

run: $(ELF)
	$(QEMU) $(QEMU_FLAGS) -kernel $(ELF)

test: host-test emu-test

host-test:
	@mkdir -p $(BUILD)/host
	$(HOSTCC) $(HOSTFLAGS) -Iinclude tests/test_sequence.c src/sequence.c -o $(BUILD)/host/test_sequence
	$(BUILD)/host/test_sequence

emu-test: all
	$(MAKE) all BUILD=$(BUILD)/fault-malloc FAULT=MALLOC
	$(MAKE) all BUILD=$(BUILD)/fault-stack FAULT=STACK
	$(PYTHON) tests/test_qemu.py --build $(BUILD) --name $(PROJECT) --qemu $(QEMU)

# Starts QEMU halted, waiting for a debugger on TCP port 1234.
debug-server: $(ELF)
	$(QEMU) $(QEMU_FLAGS) -kernel $(ELF) -S -gdb tcp::1234

gdb: $(ELF)
	$(GDB) -x debug.gdb $(ELF)

lint:
	cppcheck --enable=warning,style,performance,portability --std=c11 --error-exitcode=1 \
	    --inline-suppr --suppress=missingIncludeSystem -Iinclude src tests
	clang-tidy $(APP_SRC) -- --target=arm-none-eabi $(ARCH) -std=c11 -ffreestanding $(CPPFLAGS) \
	    -isystem "$$($(CC_ARM) -print-sysroot)/include"

format:
	clang-format -i src/*.c include/*.h tests/*.c

format-check:
	clang-format --dry-run --Werror src/*.c include/*.h tests/*.c

clean:
	rm -rf $(BUILD)

-include $(APP_OBJ:.o=.d) $(KERNEL_OBJ:.o=.d)
