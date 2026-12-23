---
id: tb-4-02-bare-metal-programming-and-startup
title: Bare-metal programming and startup
type: chapter
domain: embedded
tags: [bare-metal, startup, linker-script, vector-table, cortex-m, freestanding, newlib, semihosting, toolchain, qemu]
difficulty: 3
status: draft
prerequisites:
  - tb-1-03-memory-model-stack-heap-static
  - tb-3-02-arm-cortex-m-architecture
  - tb-3-07-linkers-loaders-and-object-files
  - tb-4-01-microcontroller-architecture
next:
  - tb-4-03-memory-mapped-io-and-registers
  - tb-4-05-interrupts-and-exceptions
  - tb-4-15-bootloaders
  - tb-4-19-stm32-development
verified: "All examples, exercise solutions and the lab built with arm-none-eabi-gcc 13.2.1 / GNU ld 2.42 and run under QEMU 8.2.2 (-M netduinoplus2 for the STM32F4 images, -M lm3s6965evb for the lab) on Linux x86-64; GDB session captured with gdb-multiarch 15.1 against QEMU's gdbstub; host code in examples/04-image-check built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror) and run clean under -fsanitize=address,undefined; lab `make test` fails on the starter and passes on solutions/lab. Not built on macOS. Nothing run on physical hardware; the ST-LINK/OpenOCD commands in section 9 were not executed."
updated: 2026-12-22
---

# 4.02 — Bare-metal programming and startup

> **Why this matters**
> On a microcontroller nothing runs before your code: no loader puts your variables in RAM, no
> C runtime prepares a stack, no operating system catches a fault. An engineer who cannot
> explain every step between power-on and `main()` cannot debug a board that stays silent, and
> "walk me through what happens at reset" is one of the most common firmware interview
> questions. This chapter is also the foundation of roadmap Project 1 (the bare-metal STM32
> driver library): its first commit is a linker script and a startup file that you wrote.

## Learning objectives

After this chapter you can:

- Describe, word by word, what a Cortex-M core reads from flash at reset and what state it is in
  when the first instruction of the reset handler executes.
- Explain why `.data` must be copied and `.bss` must be zeroed, who does it, and what a program
  observes if either step is missing.
- Write a GNU linker script from an empty file: `MEMORY`, `SECTIONS`, load address versus run
  address, exported symbols, `KEEP`, `ALIGN`, `ASSERT`.
- Write startup code in C: a vector table in its own section, weak default handlers, a reset
  handler.
- Choose and justify the build flags of a freestanding image (`-ffreestanding`, `-nostdlib`,
  `-nostartfiles`, `-lgcc`, `-mcpu`, `-mthumb`, `-mfloat-abi`) and predict which library
  routines the compiler will still call.
- Put newlib or newlib-nano under a bare-metal program by writing its system-call stubs, and
  state what it costs in flash.
- Take an ELF file apart with `size`, `nm`, `objdump`, `readelf` and the map file, and say
  exactly which bytes end up in flash.
- Describe the path from ELF to a running chip (objcopy, ST-LINK, OpenOCD, GDB remote protocol)
  and run the same image under QEMU with GDB attached.

## Prerequisites and where this leads

You need the storage classes of C and what the stack is
([1.03 — the memory model](../../01-c-programming/03-memory-model-stack-heap-static/README.md)),
sections, symbols and relocation
([3.07 — linkers, loaders and object files](../../03-machine-level/07-linkers-loaders-and-object-files/README.md)),
the Cortex-M register set and exception model
([3.02 — Arm Cortex-M architecture](../../03-machine-level/02-arm-cortex-m-architecture/README.md)),
and the picture of a microcontroller as a core plus flash, RAM and peripherals on a bus
([4.01 — microcontroller architecture](../01-microcontroller-architecture/README.md)).
Weak symbols build on linkage as covered in
[1.08](../../01-c-programming/08-preprocessor-linkage-and-qualifiers/README.md).

This chapter stops at `main()`. Touching peripherals is
[4.03 — memory-mapped I/O and registers](../03-memory-mapped-io-and-registers/README.md);
what the handlers in the vector table do is
[4.05 — interrupts and exceptions](../05-interrupts-and-exceptions/README.md); the clock tree
that `SystemInit` configures is in [4.19 — STM32 development](../19-stm32-development/README.md);
a second vector table at a different flash address is the starting point of
[4.15 — bootloaders](../15-bootloaders/README.md).

## 1. What "bare metal" means

When you run a C program on Linux, three pieces of software that you did not write do work
before the first line of `main()`:

1. **The loader** (the kernel's `execve` path plus the dynamic linker) reads the ELF file,
   maps its code into memory, copies initialised variables into writable pages, gives you
   zero-filled pages for uninitialised ones, creates a stack and jumps to the entry point.
2. **The C runtime startup** (`crt0`/`crt1`, entry symbol `_start`) sets up the C library,
   runs constructors and calls `main(argc, argv)`; when `main` returns it calls `exit`.
3. **The operating system** stays underneath for the whole run: `printf` ends in a `write`
   system call, `malloc` obtains memory with `brk`/`mmap`, a wild pointer becomes a signal.

*Bare metal* means all three are absent. The processor comes out of reset, fetches an address
from a fixed place and starts executing whatever is there. Everything in the list above either
does not happen or happens because **your image contains the code that does it**.

| Service | Hosted (Linux) | Bare metal (Cortex-M) |
|---|---|---|
| Getting code into memory | loader maps the ELF at each run | bytes are programmed into flash once; the CPU executes them in place |
| Initial stack pointer | set by the kernel | word 0 of the vector table, loaded by the core itself |
| Entry point | `_start` from `crt1.o`, found through the ELF header | word 1 of the vector table; the ELF header is not on the chip |
| Initialised variables | loader copies them from the file | startup code copies them from flash to RAM |
| Zeroed variables | kernel hands out zero pages | startup code writes the zeros |
| `printf`, `malloc` | libc + system calls | absent, or a C library with stubs you write (section 7) |
| Faults | signal, core dump | an exception handler you provide, or a locked-up core |
| `main` returns | `exit()`, process ends | there is nowhere to return to |

The C standard has a name for this situation: a **freestanding implementation**, in which only
a small set of headers is required to exist (`<stdint.h>`, `<stddef.h>`, `<stdbool.h>`,
`<limits.h>`, `<stdarg.h>`, `<float.h>`, `<iso646.h>`, `<stdalign.h>`, `<stdnoreturn.h>`) and
the name and type of the startup function are implementation-defined. A *hosted* implementation
is what you have used so far. The rest of the chapter builds the missing pieces one at a time.

## 2. From power-on to the first instruction

### What the core does by itself

A Cortex-M3/M4 core leaving reset does exactly two memory reads before it executes anything
(ARMv7-M Architecture Reference Manual, section "Reset behavior"):

1. It reads the 32-bit word at the start of the **vector table** and loads it into the main
   stack pointer, MSP, with the two low bits forced to zero.
2. It reads the next word, the **reset vector**. Bit 0 goes into the T (Thumb) bit of the
   execution program status register; the remaining bits, with bit 0 cleared, go into the PC.

Then it starts fetching instructions at PC. Nothing else is initialised: no other register has
a defined value you may rely on except LR, which holds `0xFFFFFFFF`.

The vector table is an array of 32-bit words. Entry $n$ belongs to exception number $n$:

| Entry | Offset | Content |
|---|---|---|
| 0 | `0x00` | initial MSP value (data, not a code address) |
| 1 | `0x04` | Reset |
| 2 | `0x08` | NMI |
| 3 | `0x0C` | HardFault |
| 4–6 | `0x10`–`0x18` | MemManage, BusFault, UsageFault |
| 7–10 | `0x1C`–`0x28` | reserved |
| 11 | `0x2C` | SVCall |
| 12 | `0x30` | DebugMonitor |
| 13 | `0x34` | reserved |
| 14 | `0x38` | PendSV |
| 15 | `0x3C` | SysTick |
| 16 + k | `0x40 + 4k` | device interrupt *k* (IRQ *k*) |

Three consequences are worth stating explicitly.

**The stack exists before any code runs.** Because the hardware loads MSP, the reset handler
can be an ordinary C function that pushes registers in its first instruction. On most other
architectures the first instructions must be assembly that sets up a stack; this is the reason
Cortex-M startup code can be written entirely in C. Cortex-M stacks are *full-descending*: a
push first decrements SP by 4 and then stores, so the initial value is the address one past
the last usable byte — the end of RAM is a valid initial SP. The procedure-call standard
(AAPCS) requires SP to be a multiple of 8 at every public function boundary, so the initial
value must be too.

**Bit 0 of every vector must be 1.** Cortex-M executes only the Thumb instruction set; the T
bit says so. Instructions are 16 or 32 bits wide and always start at even addresses, so bit 0
of a code address is free, and Arm uses it as the "this is Thumb code" flag whenever an address
is loaded into the PC from data. A vector `0x080001F5` means "function at `0x080001F4`, Thumb".
A vector with bit 0 clear makes the first instruction raise a UsageFault (INVSTATE), which
escalates to HardFault. You never add the bit by hand: the linker sets it in every address of
a symbol that the assembler marked as a Thumb function, which the compiler does for you.

**Where the table is.** After reset the Vector Table Offset Register (`SCB->VTOR`, address
`0xE000ED08`) is 0, so the core reads addresses `0x00000000` and `0x00000004`. STM32 flash,
however, is at `0x08000000`. The chip bridges the gap by *aliasing*: depending on the BOOT
pins sampled at reset, the region at address 0 mirrors main flash, the factory ROM bootloader
("system memory") or SRAM (RM0390, section "Boot configuration"). With BOOT0 low, the default
on a Nucleo board, reading address 0 returns the first word of flash. An image linked for
`0x08000000` therefore boots, and its handlers run from their real addresses because the
vectors contain `0x0800xxxx` values.

The core's state at the first instruction: **Thread mode, privileged, using MSP, interrupts
not masked** (`PRIMASK` = 0) — but every device interrupt is disabled in the NVIC, so only
faults and NMI can occur. On an STM32F446 the clock is the internal 16 MHz RC oscillator (HSI)
and all peripherals are held in reset with their clocks gated off.

A qualitative picture of power-on (not to scale; the real delays are in DS10693, table
"Embedded reset and power control block characteristics"):

```text
VDD    ______/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾   supply crosses the
              ^ power-on-reset threshold                        POR threshold
NRST   ___________________/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾   reset released after a delay
HSI    ___________________|‾|_|‾|_|‾|_|‾|_|‾|_|‾|_|‾|_|‾|_|‾|_|‾|   16 MHz internal oscillator
core   - - - held in reset - - |rd 0x0|rd 0x4| Reset_Handler ...    two reads, then your code
                                MSP    PC,T
```

### What your code must do next

RAM contains arbitrary values after power-on. Every `static` or global variable of your
program lives at a RAM address chosen by the linker, and none of them has its value yet. The
first code that runs — by convention called `Reset_Handler` — therefore has three jobs before
it may call `main`:

```mermaid
sequenceDiagram
    participant HW as Reset circuit
    participant Core as Cortex-M core
    participant RH as Reset_Handler (flash)
    participant RAM as RAM
    participant App as main()
    HW->>Core: release reset
    Core->>Core: MSP = word at 0x00, PC = word at 0x04 (bit 0 -> T)
    Core->>RH: first instruction (Thread mode, privileged, MSP)
    RH->>RH: SystemInit(): hardware that cannot wait (VTOR, FPU access, clock)
    RH->>RAM: copy .data initial values from flash to RAM
    RH->>RAM: write zeros over .bss
    RH->>App: call main()
    App-->>RH: return (should not happen)
    RH->>RH: park: infinite loop, or reset
```

You can watch the first step. QEMU started with `-S` halts the model before the first
instruction, and GDB shows the state the "hardware" produced from the worked example's image
(real session; the full command list is in the worked example):

```text
Reset_Handler () at startup.c:83
sp             0x20020000          0x20020000
pc             0x80001f4           0x80001f4 <Reset_Handler>
xpsr           0x41000000          1090519040
0x8000000 <g_vectors>:	0x20020000	0x080001f5	0x080001c5	0x080001c5
```

SP equals word 0. PC equals word 1 without its low bit. `xpsr` has bit 24 set — that is the T
bit. No instruction has executed yet.

## 3. Why RAM needs preparing: `.data` and `.bss`

The compiler sorts everything it emits into **sections** according to what must happen to it at
run time:

| C source | Section | Lives in | Bytes in the image? |
|---|---|---|---|
| function bodies | `.text` | flash | yes |
| `const` objects, string literals | `.rodata` | flash | yes |
| `int g = 42;` `static int s = 7;` (non-zero initialiser) | `.data` | **RAM** | **yes — the initial values** |
| `int g;` `static int s;` `int z = 0;` | `.bss` | RAM | no — only a size |
| locals | (stack) | RAM | no |

`.rodata` is easy: the value never changes, so it can be read straight from flash. `.bss` is
easy to store: C defines the initial value of every static object without an initialiser as
zero, so the image only needs to record how many bytes to clear.

`.data` is the interesting one. The variable must be in RAM because the program writes to it.
Its initial value must be in flash because flash is the only memory that survives power-off.
One section therefore has **two addresses**:

- the **VMA** (virtual memory address; on a microcontroller simply the *run address*): where the
  code expects the variable, in RAM. Every instruction that touches `g` uses this address.
- the **LMA** (load memory address): where the initial bytes are stored in the image, in flash.

On Linux the loader copies from one to the other. Here, `Reset_Handler` does, with a loop that
needs three numbers from the linker: where the image is (`_sidata`), and where the run-time
copy starts and ends (`_sdata`, `_edata`). Zeroing `.bss` needs two more (`_sbss`, `_ebss`).

```mermaid
flowchart LR
    subgraph FLASH["Flash 0x0800_0000 (survives power-off)"]
        direction TB
        V[".isr_vector<br/>word 0: initial MSP<br/>word 1: Reset_Handler | 1"]
        T[".text<br/>code"]
        R[".rodata<br/>constants, strings"]
        DI[".data image at LMA<br/>starts at _sidata"]
        V --- T --- R --- DI
    end
    subgraph SRAM["RAM 0x2000_0000 (arbitrary after power-on)"]
        direction TB
        D[".data at VMA<br/>_sdata .. _edata"]
        B[".bss<br/>_sbss .. _ebss"]
        FREE["free: heap grows up,<br/>stack grows down"]
        S["_estack = end of RAM"]
        D --- B --- FREE --- S
    end
    DI -- "Reset_Handler copies" --> D
    Z(["Reset_Handler writes zeros"]) --> B
```

The budget follows directly. With $s_x$ the size of section $x$:

$$\text{flash used} = s_{\text{vectors}} + s_{\text{text}} + s_{\text{rodata}} + s_{\text{data}}
\qquad
\text{RAM used} = s_{\text{data}} + s_{\text{bss}} + \text{stack} + \text{heap}$$

`.data` is paid for twice — once in each memory. For the worked example
(`.isr_vector` 0x1C4, `.text` 0x38C, `.rodata` 0x314, `.data` 4, `.bss` 8 bytes):

$$\text{flash} = 452 + 908 + 788 + 4 = 2152 \text{ bytes},\qquad
\text{static RAM} = 4 + 8 = 12 \text{ bytes}$$

and 2152 is, to the byte, the size of the `.bin` file that would be programmed into the chip.

What goes wrong without the two loops is worth predicting before you see it. Without the copy,
`g` reads as whatever was in RAM — on real silicon something arbitrary, under QEMU zero. Without
the clear, a `static int count;` starts with garbage on hardware — and *works* under QEMU,
whose RAM is zero-filled at start. That is why the lab at the end of this chapter has to
dirty RAM deliberately to prove that a `.bss` loop exists.

## 4. Linker scripts from first principles

The linker's job (chapter 3.07) is to merge the sections of all object files and assign
addresses. On a PC it uses a built-in script describing a Linux process
(`arm-none-eabi-ld --verbose` prints the built-in one for this toolchain). A microcontroller's
memory map is unknown to the toolchain, so you supply the script with `-T file.ld`. A script
answers three questions.

### MEMORY: what exists

```ld
/* examples/01-from-scratch/minimal.ld (excerpt) */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}
```

Each line names a region, gives its start and size, and optionally lists attributes (`r`ead,
`w`rite, e`x`ecute) that the linker uses only to place sections you did not place explicitly.
The numbers come from the datasheet (section "Reading the documentation"). The most valuable
effect of `MEMORY` is a hard error — `region 'FLASH' overflowed by N bytes` — the moment the
program no longer fits, instead of an image that silently wraps or overlaps.

### SECTIONS: what goes where

Two kinds of section are involved, and the syntax only makes sense once they are kept apart:

- **Input sections** are what the compiler produced, one set per object file: `.text.main` in
  `main.o`, `.data.g_boot_magic` in `main.o`, and so on.
- **Output sections** are what the final ELF contains. Each statement of the form
  `name : { patterns } > REGION` creates one output section and lists, in order, the input
  sections to pour into it.

```ld
/* examples/01-from-scratch/minimal.ld (excerpt) */
    .text :
    {
        *(.text .text.*)        /* .text.<name> appears with -ffunction-sections */
    } > FLASH
```

`*(.text .text.*)` reads "from every input file (`*`), take the input sections named `.text` or
matching `.text.*`". The second pattern matters: with `-ffunction-sections -fdata-sections`
the compiler gives every function and object its own input section (`.text.main`,
`.data.g_boot_magic`) so that the linker can discard unused ones with `--gc-sections`. A script
that only says `*(.data)` then matches nothing. The leftover input sections become **orphans**:
the linker places them wherever it sees fit, outside your start/end symbols, and the startup
code never initialises them. Exercise 6 contains this bug.

Statements are processed top to bottom, and within a region each output section starts where
the previous one ended. Order in the script is order in memory.

### The location counter

Inside `SECTIONS`, the symbol `.` is the **location counter**: the address the linker has
reached. Reading it gives the current address; assigning to it moves forward (leaving a gap).
`. = ALIGN(4);` rounds it up to the next multiple of 4. `_sdata = .;` is not a C assignment:
it defines a *symbol* named `_sdata` whose value is the current address.

### VMA and LMA in the script

```ld
/* examples/01-from-scratch/minimal.ld (excerpt) */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);           /* the copy loop moves whole words */
        _edata = .;
    } > RAM AT> FLASH

    _sidata = LOADADDR(.data);
```

`> RAM` sets the VMA: the location counter, and so `_sdata` and `_edata`, are RAM addresses.
`AT> FLASH` sets the LMA: the section's bytes are stored at the next free address of `FLASH`.
`LOADADDR(.data)` returns that load address; `ADDR(.data)` would return the VMA. A section
without `AT>` has LMA = VMA, which is right for everything that is used in place.

`.bss` is declared `(NOLOAD)` and placed `> RAM`: it occupies addresses but has no bytes in the
image, so it needs no load address.

### Symbols exported to C

| Symbol | Meaning | Used by |
|---|---|---|
| `_estack` | initial MSP: `ORIGIN(RAM) + LENGTH(RAM)` | vector table entry 0 |
| `_sidata` | LMA of `.data` (in flash) | copy loop source |
| `_sdata`, `_edata` | VMA start/end of `.data` (in RAM) | copy loop destination |
| `_sbss`, `_ebss` | start/end of `.bss` | zero loop |

These names are a convention from ST's linker scripts, not anything the toolchain requires;
Arm's CMSIS examples use `__data_start__`, `__bss_start__` and so on. A linker symbol is **an
address with no storage behind it**. In C you declare it as some object and take its address:

```c
extern uint32_t _sdata;          /* there is no variable here ...              */
uint32_t *p = &_sdata;           /* ... only an address, and this is its value */
```

Writing `p = _sdata;` (without `&`) reads four bytes *from* that address — a classic bug that
compiles without warning if you add a cast. Declaring the symbols as `uint32_t` also makes a
promise to the compiler: that the address is a multiple of 4. The `ALIGN(4)` statements in the
script are what keep that promise.

### KEEP, ALIGN, ASSERT

- **`KEEP(*(.isr_vector))`** — with `--gc-sections` the linker discards every input section that
  nothing reachable from the entry point refers to. No code refers to the vector table; only the
  hardware reads it. Without `KEEP` it disappears and flash begins with whatever function comes
  first.
- **`ALIGN(n)`** — the loops in `Reset_Handler` move 32-bit words, so both ends of `.data` and
  `.bss`, and the load address, must be multiples of 4. A 5-byte array at the end of `.data`
  would otherwise leave `_edata` three bytes short of a word boundary.
- **`ASSERT(condition, "message")`** — turns a layout rule into a link error. The example's
  script refuses to link if the table is not at the start of flash, if the stack top is not
  8-byte aligned, or if `.data` + `.bss` leave less than 1 KiB for the stack.

`ENTRY(Reset_Handler)` records the entry point in the ELF header. The chip never sees it — it
reads vector 1 — but debuggers and QEMU's ELF loader use it, and `--gc-sections` treats it as a
root.

### The map file

`-Wl,-Map=file.map` makes the linker write down every decision. It is the primary document
for "where did my flash go?" and "why is this symbol here?". For the worked example:

```text
.data           0x20000000        0x4 load address 0x08000864
                0x20000000                        . = ALIGN (0x4)
                0x20000000                        _sdata = .
 *(.data .data.*)
 .data.g_boot_magic
                0x20000000        0x4 build/main.o
                0x20000000                g_boot_magic
                0x20000004                        . = ALIGN (0x4)
                0x20000004                        _edata = .
                0x08000864                        _sidata = LOADADDR (.data)
```

Read it as: output section, VMA, size, LMA; then, indented, each script statement with the
value it produced and each input section with its address, size and the object file it came
from. Other parts of the file list *discarded input sections* (what `--gc-sections` removed),
the *memory configuration*, and for every archive member **which symbol caused it to be pulled
in** — the way to find out why `printf` dragged in 20 KiB.

## 5. Startup code in C

### The vector table

```c
/* examples/01-from-scratch/startup.c (excerpt) */
__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16 + 97] = {
    (vector_t)(uintptr_t)&_estack,  /*  0  initial main stack pointer - data, not code           */
    Reset_Handler,                  /*  1  reset: the linker stores the address with bit 0 set   */
    NMI_Handler,                    /*  2                                                        */
    HardFault_Handler,              /*  3                                                        */
```

The table is a `const` array of function pointers. Left alone, the compiler would put it in
`.rodata`, and it would land somewhere in the middle of flash. The **section attribute** gives
it an input section of its own, `.isr_vector`, that the linker script places first. `used`
stops the *compiler* from dropping an object nothing refers to; `KEEP` does the same against
the *linker*. Entry 0 is not a function at all, hence the cast.

The table must be long enough for the highest interrupt number the device can raise. The
STM32F446 has device interrupts 0–96 (`FMPI2C1_ER_IRQn = 96` in `stm32f446xx.h`), so 16 + 97 =
113 entries, 452 bytes. If an interrupt beyond the end of the table fires, the core reads
whatever follows the table — the first instructions of `.text` — as a handler address.

### Weak symbols and aliases

A vector table needs an address for every entry at link time, but an application implements
only a few handlers. Two GCC attributes solve this:

```c
/* examples/01-from-scratch/startup.c (excerpt) */
#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))
void SysTick_Handler(void)    WEAK_DEFAULT;
```

`alias` makes `SysTick_Handler` a second name for the code of `Default_Handler` (no extra
flash). `weak` tells the linker: if any other object file contains a normal (*strong*)
definition of `SysTick_Handler`, use that one and drop this. So "installing an interrupt
handler" on a Cortex-M is nothing more than **defining a function with the right name**; the
linker writes its address into the table. The worked example's map file shows nine handler
names sharing one address and `SysTick_Handler` elsewhere, in `main.o`.

The mechanism fails silently in one direction: misspell the name (`Systick_Handler`) and you
have defined an unrelated function; the weak default stays in the table. `nm` shows the
difference — `W` for a weak symbol, `T` for a strong one.

### The reset handler

```c
/* examples/01-from-scratch/startup.c (excerpt) */
void Reset_Handler(void)
{
    SystemInit();

    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }

    int rc = main();
    semihost_exit(rc);
    for (;;) { }
}
```

Until the two loops have finished, this function may not use any static variable — none has
its value yet. It may use locals: they are in registers or on the stack, and the stack has been
valid since reset. If `main` returns there is no caller, so the handler must do *something*
deliberate: loop, or request a reset. (The examples report the return value through
semihosting so that an automated test gets an exit status; section 7.)

Vendor startup files do the same in assembly, and usually two more things: call
`__libc_init_array` (runs C++ static constructors and functions marked
`__attribute__((constructor))`; needed with C++ or some C libraries), and set SP explicitly
at the top, which makes the code robust against being entered by a jump instead of a real
reset.

### SystemInit and the clock, in one page

CMSIS, Arm's software interface standard, reserves the name `SystemInit` for "hardware setup
that must be done before `main`", called from the reset handler. In vendor code it typically:

- grants access to the floating-point unit (`SCB->CPACR`; section 6),
- sets `SCB->VTOR` when the vector table is not at the reset default,
- optionally configures the clock tree: start the external crystal or the PLL, **raise the
  flash wait states first** (at higher clock frequencies flash needs more cycles per read:
  `FLASH->ACR` `LATENCY` field), then switch the system clock (`RCC->CFGR` `SW` field).

Some startup files call `SystemInit` *before* the `.data`/`.bss` loops. Then it must not rely
on any static variable, and anything it stores in one is overwritten a few instructions later.
The example's `SystemInit` only writes VTOR, and is itself a weak function so that an
application can replace it.

The register-level sequence belongs to chapter 4.19. Two facts are enough here: after reset
an STM32F446 runs from the 16 MHz HSI with no configuration at all, which is sufficient for
everything in this chapter; and QEMU does not model the RCC — a loop waiting for
`RCC_CR_HSERDY` or `RCC_CR_PLLRDY` never ends there (see the kit's README).

## 6. Freestanding builds: the flags and what they do not remove

The compiler driver `arm-none-eabi-gcc` normally compiles for a hosted environment and links
`crt0.o`, `libc`, `libm`-as-needed and `libgcc`. Bare-metal builds switch parts of that off.

| Flag | Stage | Effect |
|---|---|---|
| `-mcpu=cortex-m4` | compile + link | Selects the instruction set (ARMv7E-M) and tuning. Code for the wrong core contains instructions the real one does not have. |
| `-mthumb` | compile + link | Thumb encoding — the only one any Cortex-M executes. |
| `-mfloat-abi=soft` / `softfp` / `hard` | compile + link | `soft`: no FPU instructions; float maths is library calls. `softfp`: FPU instructions, but float arguments travel in integer registers. `hard`: FPU instructions and float arguments in FPU registers. Every object and library in the link must agree. |
| `-mfpu=fpv4-sp-d16` | compile + link | Which FPU: the Cortex-M4F has a single-precision unit; `double` is still software. |
| `-ffreestanding` | compile | Tells the compiler no hosted library exists: `main` is an ordinary function, and built-in knowledge of library functions is off (implies `-fno-builtin`). |
| `-nostartfiles` | link | Do not link `crt0.o`. You supply the startup; the default libraries stay. |
| `-nodefaultlibs` | link | Do not link `libc`/`libgcc` automatically; `crt0.o` stays. |
| `-nostdlib` | link | Both of the above. Nothing is linked that you did not name. |
| `-lgcc` | link | Link the compiler's own runtime library explicitly (needed with `-nostdlib`). |

The `-m` flags must also be given at link time: they select the **multilib** directory, the
pre-built variant of `libgcc` and `libc` matching your core and float ABI
(`arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -print-libgcc-file-name` prints
`.../thumb/v7e-m/nofp/libgcc.a` here; with `-mfloat-abi=hard -mfpu=fpv4-sp-d16` it prints
`.../thumb/v7e-m+fp/hard/libgcc.a`).

### libgcc: the compiler's own helpers

`libgcc` is not a C library. It contains the routines the compiler calls when one C operator
needs more than a few instructions on the target: 64-bit division (`__aeabi_uldivmod`),
software floating point (`__aeabi_fmul`, `__aeabi_f2uiz`), and on cores without a divide
instruction even 32-bit division. The names are fixed by Arm's run-time ABI. You cannot see
these calls in the source, so you find out at link time:

```text
ld: build/soft/work.o: in function `average_ns':
work.c:29:(.text.average_ns+0x4): undefined reference to `__aeabi_uldivmod'
ld: build/soft/work.o: in function `scale':
work.c:36:(.text.scale+0x6): undefined reference to `__aeabi_fmul'
```

(real output of `make demo-missing-libgcc` in `examples/02-freestanding`). The fix is `-lgcc`
at the *end* of the link line — the linker resolves archives left to right.

### memcpy and memset: called without being called

GCC requires every environment, freestanding included, to provide `memcpy`, `memmove`,
`memset` and `memcmp` (GCC manual, "Language Standards Supported by GCC"), because it emits
calls to them for plain language constructs:

```c
/* examples/02-freestanding/work.c (excerpt) */
void record(const struct sample *s)
{
    g_last = *s;                    /* 256-byte struct assignment -> memcpy */
}
```

`-ffreestanding` and `-fno-builtin` do not prevent this; the first link without a `memcpy`
says so (`make demo-missing-libc`):

```text
ld: build/soft/work.o: in function `record':
work.c:14:(.text.record+0xa): undefined reference to `memcpy'
ld: build/soft/work.o: in function `make_blank':
work.c:20:(.text.make_blank+0xe): undefined reference to `memset'
```

So a "no library" project either links newlib just for these (section 7) or carries its own
four functions (`examples/02-freestanding/mini_libc.c`). Writing them has one trap. At `-O2`
in the compiler's default hosted mode, GCC recognises a clearing or copying loop and replaces
it with a library call. `make demo-loop-idiom` compiles the `.bss` loop of every startup file
both ways:

```text
--- -O2 -ffreestanding ---
   6:	f840 3b04 	str.w	r3, [r0], #4
   a:	4281      	cmp	r1, r0
   c:	d8fb      	bhi.n	6 <clear_words+0x6>
--- -O2 (hosted, the compiler's default) ---
  10:	f7ff bffe 	b.w	0 <memset>
			10: R_ARM_THM_JUMP24	memset
```

With GCC 13 and `-ffreestanding` the loop stays a loop. Without it, a `memset` written as a
loop becomes a function that calls itself, and a startup file's `.bss` loop calls a `memset`
that may not exist. Compile startup code and your own `mem*` functions with `-ffreestanding`,
and add `-fno-tree-loop-distribute-patterns` where the guarantee must not depend on a compiler
version.

### The FPU is off until you turn it on

`-mfloat-abi=hard` changes `x * 1.5f` from a call into one instruction:

```text
--- scale() compiled for soft float ---
 800048e:	f000 f815 	bl	80004bc <__aeabi_fmul>
--- scale() compiled for hard float ---
 80004b8:	ee20 0a27 	vmul.f32	s0, s0, s15
```

but the Cortex-M4 leaves reset with its FPU disabled: fields CP10 and CP11 of `SCB->CPACR`
(`0xE000ED88`, bits 20–23) are 0 and the first FPU instruction raises a UsageFault (NOCP).
`make demo-fpu` runs the same hard-float image twice:

```text
--- hard float, FPU not enabled (expected: Default_Handler, status 70) ---
...
64-bit divide : 10000000000 / 4 = 2500000000

[startup] unhandled exception -> Default_Handler
exit status 70
--- hard float, FPU enabled (expected: PASS, status 0) ---
FPU enabled through CPACR
...
float multiply: 2.0 * 1.5 = 3
PASS
```

Enabling the FPU is therefore a startup duty (`SystemInit`), and it must happen before any
function the compiler might have decided to use FPU registers in.

## 7. A C library on bare metal

`printf`, `malloc`, `strtol` and `<math.h>` are far more code than you want to write.
**newlib** is the C library shipped with the `arm-none-eabi` toolchain, designed for systems
without an OS. It implements the portable part of the library and delegates everything
OS-specific to a small set of functions with a leading underscore that *you* provide:

| Stub | Called by | Minimal bare-metal implementation |
|---|---|---|
| `_write(fd, buf, len)` | `printf`, `puts`, `fwrite` | send the bytes out of a UART |
| `_read(fd, buf, len)` | `scanf`, `getchar` | read a UART, or return 0 |
| `_sbrk(increment)` | `malloc` (and `printf`, for stream buffers) | move a "program break" pointer through the RAM between `.bss` and the stack |
| `_close`, `_fstat`, `_isatty`, `_lseek` | stdio internals | trivial constants |
| `_exit`, `_kill`, `_getpid` | `exit`, `abort` | loop or reset |

Without them the link fails, and the list of undefined symbols *is* the to-do list (real
output of `make demo-missing-syscalls` in `examples/03-newlib`):

```text
undefined reference to `_close'
undefined reference to `_fstat'
undefined reference to `_isatty'
undefined reference to `_lseek'
undefined reference to `_read'
undefined reference to `_sbrk'
undefined reference to `_write'
```

The interesting stub is `_sbrk`, because it defines the heap. The heap starts at the end of
`.bss` (a linker symbol) and grows upward; the stack starts at the end of RAM and grows
downward; nothing but a check in `_sbrk` keeps them apart:

```c
/* examples/03-newlib/syscalls.c (excerpt) */
    if (increment > 0 && (heap_end + increment + HEAP_STACK_GAP) > stack_now) {
        errno = ENOMEM;                     /* malloc() sees -1 and returns NULL */
        return (void *)-1;
    }
```

Three link-time choices exist:

- `--specs=nano.specs` selects **newlib-nano**, a build of the same library optimised for size:
  smaller `printf` family, simpler `malloc`. Floating-point formatting is left out unless you
  ask for it with `-u _printf_float`.
- `--specs=nosys.specs` links `libnosys`, stubs that just return errors: the link succeeds,
  `printf` prints nowhere. Useful only to get going.
- `--specs=rdimon.specs` links stubs that use **semihosting** (below).

In all cases use `-nostartfiles`, not `-nostdlib`: you keep your own startup but want the
default libraries.

### What it costs

One program, four builds (`make sizes` in `examples/03-newlib`, GCC 13.2 `-Os`; `bss` includes
2048 bytes that the kit's linker script reserves as a stack check):

```text
   text	   data	    bss	    dec	    hex	filename
    880	      0	   2048	   2928	    b70	build/bare/app.elf
   7688	     92	   2380	  10160	   27b0	build/nano/app.elf
  20796	    456	   2384	  23636	   5c54	build/nanofloat/app.elf
  27740	   1716	   2428	  31884	   7c8c	build/full/app.elf
```

Flash cost is `text + data`: 880 bytes with hand-written output routines, 7,780 with
newlib-nano's `printf` and `malloc`, 21,252 once `%f` is linked in, 29,456 with full newlib —
about 6 % of a 512 KiB part, but all of a 32 KiB one. RAM matters as much: full newlib carries
1.7 KiB of initialised data. `printf` is also not interrupt-safe and uses a surprising amount
of stack. Many production firmwares therefore use a small dedicated formatter and no heap at
all; the point is to make the choice knowingly and measure it.

### Semihosting

Semihosting lets target code use the *debugger's* host for I/O. The target loads an operation
number into `r0` and a parameter pointer into `r1` and executes `BKPT 0xAB`; a debugger (or
QEMU) that has semihosting enabled intercepts the breakpoint, performs the operation — write
to the host console, open a host file, exit — puts the result in `r0` and resumes the target.
It needs no UART and no pins, which makes it ideal for automated tests under an emulator:
every `make test` in this repository ends with a semihosting `SYS_EXIT_EXTENDED` whose status
becomes QEMU's exit code.

The costs: each call halts the CPU for a debugger round trip (milliseconds on hardware — it
destroys timing), and without a debugger attached the `BKPT` raises a fault and escalates to
HardFault. Firmware that leaves semihosting calls in a release build runs on the bench and
dies in the field. The kit's `semihost.h` compiles the calls away with `-DNO_SEMIHOSTING`.

## 8. The toolchain, the ELF file, and what actually gets flashed

`arm-none-eabi-` is the target prefix: Arm architecture, no operating system, Embedded ABI.

```mermaid
flowchart LR
    C["*.c"] -->|"gcc -c<br/>(cpp, cc1, as)"| O["*.o<br/>relocatable ELF"]
    LD["script.ld"] --> L
    O --> L["gcc (driver) -> ld"]
    A["libgcc.a, libc_nano.a"] --> L
    L --> E["image.elf<br/>+ image.map"]
    E -->|"objcopy -O binary"| B["image.bin"]
    E -->|"objcopy -O ihex"| H["image.hex"]
    E -->|"size, nm, objdump, readelf"| I["inspection"]
    E -->|"gdb: symbols + load"| G["debugger"]
    B --> P["flash programmer"]
    H --> P
    E --> Q["qemu -kernel"]
```

| Tool | Question it answers |
|---|---|
| `gcc` (driver) | runs preprocessor, compiler, assembler and linker with the right multilib; add `-v` to see the exact link line |
| `ld` | merges sections, assigns addresses, resolves symbols (invoke it through `gcc`) |
| `size` | how many bytes of code, initialised data and zeroed data? |
| `nm -n` | which symbol is at which address, and is it strong (`T`, `D`, `B`), weak (`W`) or absolute (`A`)? |
| `objdump -h` | section table with VMA, LMA and flags |
| `objdump -d` / `-S` / `-s` | disassembly / disassembly with source / raw section contents |
| `readelf -l`, `-S`, `-s` | program headers (segments), section headers, symbol table as stored |
| `objcopy` | convert ELF to the raw formats programmers want |
| `gdb` | run-time inspection; also loads the image through a debug probe |

### What is in the ELF, and what is not flashed

The ELF file for the worked example is 36,292 bytes; the chip receives 2,152. The ELF is a
container holding: the section contents that must be loaded (`.isr_vector`, `.text`, `.rodata`,
`.data`); descriptions of sections that have no contents (`.bss`); the symbol table; DWARF
debug information (`.debug_*`, most of the file with `-g3`); and two tables describing all of
it — *section headers* for linkers and tools, *program headers* for loaders:

```text
Program Headers:
  Type           Offset   VirtAddr   PhysAddr   FileSiz MemSiz  Flg Align
  LOAD           0x001000 0x08000000 0x08000000 0x00864 0x00864 R E 0x1000
  LOAD           0x002000 0x20000000 0x08000864 0x00004 0x0000c RW  0x1000
```

A loader's rule is: for each `LOAD` segment, write `FileSiz` bytes at **`PhysAddr`** (the
LMA). The second segment says: 4 bytes of file content go to `0x08000864` (flash); at run time
the segment is 12 bytes at `0x20000000` (`.data` + `.bss`). Nothing is ever loaded into RAM —
which is correct, because nothing *can* be at power-on.

`objcopy -O binary` writes the loadable contents ordered by LMA from the lowest to the highest,
filling gaps, and nothing else: no addresses, no symbols. The first 8 bytes of the result are
the first 8 bytes the core will read:

```text
000000 20020000 080001f5 080001c5 080001c5
```

Because a `.bin` has no address information, whoever flashes it must be told the base address.
Intel HEX (`-O ihex`) is a text format whose records carry addresses, so the file is
self-describing; many factory tools expect it. A wrong LMA shows up here dramatically: if
`.data` is given LMA = VMA = `0x20000000`, the binary must span from `0x08000000` to
`0x20000004` and `objcopy` writes a 400 MB file.

`nm` and `objdump` print function addresses with bit 0 cleared (`080001f4 T Reset_Handler`),
`readelf -s` prints the symbol value as stored (`080001f5`): same function, two conventions.

## 9. Flashing and debugging paths

Nothing in this section was executed on hardware for this chapter; it describes the standard
path so that you recognise the pieces when the board is on your desk.

A Cortex-M has a debug port, **SWD** (Serial Wire Debug: two pins, `SWDIO` and `SWCLK`), that
gives an external probe access to the core's debug registers and, through them, to all memory.
A probe can halt the core, read and write registers and RAM, and program flash by driving the
chip's flash controller. The NUCLEO-F446RE has a probe on board, an **ST-LINK**, connected to
your computer by USB; it also provides a virtual serial port wired to USART2 and a USB
mass-storage drive onto which a `.bin` can be dropped (UM1724).

```mermaid
flowchart LR
    GDB["gdb<br/>(has the ELF: symbols, source lines)"]
    GDB <-->|"GDB Remote Serial Protocol<br/>TCP, e.g. :3333"| SRV["gdb server<br/>OpenOCD / st-util / QEMU gdbstub"]
    SRV <-->|"USB"| PROBE["ST-LINK probe"]
    PROBE <-->|"SWD: SWDIO, SWCLK"| DAP["debug port of the STM32"]
    SRV -.->|"QEMU: no probe,<br/>the server is inside the emulator"| EMU["emulated core + memory"]
```

**GDB never talks to hardware.** It speaks the *Remote Serial Protocol* (RSP) to a server.
RSP is plain text over a byte stream: packets of the form `$payload#checksum`, each
acknowledged with `+`. A handful of commands is the whole debugger: `g`/`G` read/write all
registers, `m addr,len`/`M` read/write memory, `c` continue, `s` step, `Z0`/`Z1` insert a
software/hardware breakpoint, and the `vFlash…` family for programming flash. The server
translates these into probe operations. **OpenOCD** is the usual open-source server; QEMU has
one built in (`-gdb tcp::3333`), which is why the same GDB commands work against both.

Typical invocations on hardware (not run here; check them against the tool's manual):

```text
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg      # server: gdb on :3333
arm-none-eabi-gdb build/minimal.elf
(gdb) target extended-remote :3333
(gdb) load                    # programs every LOAD segment at its LMA
(gdb) monitor reset halt      # 'monitor' passes a command to OpenOCD itself
(gdb) break main
(gdb) continue
```

`load` uses the ELF's program headers, so the addresses come from your linker script. Tools
that take a raw binary need the address on the command line, for example
`st-flash write build/minimal.bin 0x08000000` (from the open-source `stlink` tools).

Under QEMU the same image runs with no probe at all: `-kernel image.elf` loads the `LOAD`
segments at their LMAs and resets the model. Two differences from hardware matter for this
chapter. QEMU's RAM is zero at start. And QEMU will happily load a segment whose LMA is in RAM
— an image with that linker-script bug works in the emulator and from GDB's `load`, and fails
only after a real power cycle. Booting the raw `.bin` (`make run-bin`) closes that gap,
because a `.bin` can only describe flash.

## 10. The repository kit, line by line

Every firmware lab in this repository builds on three files in
[`firmware-labs/common/qemu-stm32f4/`](../../../firmware-labs/common/qemu-stm32f4/README.md).
Open them next to this section; line numbers refer to those files.

### `stm32f4_qemu.ld`

- **Line 8** `ENTRY(Reset_Handler)`: for the ELF header and `--gc-sections` only.
- **Lines 10–14** `MEMORY`: 512 KiB flash and 128 KiB RAM, the STM32F446RE's sizes, which also
  fit inside QEMU's larger STM32F405 model. RAM is marked `rwx`; code could be placed there.
- **Line 16** `_estack = ORIGIN(RAM) + LENGTH(RAM)` = `0x20020000`, top of RAM.
- **Line 17** `_min_stack_size = 0x800`: used only by the check in lines 60–64.
- **Lines 21–26** `.isr_vector`, first in `FLASH`, inside `KEEP`.
- **Lines 28–35** one `.text` output section for both code and `.rodata` (the worked example
  keeps them apart so that `objdump -h` shows them separately; both layouts are common). The
  pattern `*(.text*)` also covers the per-function sections. The final `ALIGN(4)` word-aligns
  what follows in flash: the `.data` image.
- **Line 37** `.ARM.exidx`: exception-unwinding index that some `libgcc` routines carry.
- **Line 39** `_sidata = LOADADDR(.data)`. A forward reference is fine; the linker evaluates it
  after layout.
- **Lines 41–48** `.data` with `> RAM AT > FLASH`: section 4.
- **Lines 50–58** `.bss (NOLOAD)`, including `*(COMMON)` for tentative definitions compiled
  with `-fcommon`.
- **Lines 60–64** `._stack_check`: a section with no contents that advances the location counter
  by 2 KiB after `.bss`. It does not position the stack — the stack still starts at `_estack` —
  it only makes `RAM` overflow, and the link fail, when less than 2 KiB remains. Side effect:
  `size` counts these 2048 bytes as `bss` (visible in the table of section 7).
- **Line 66** `/DISCARD/` drops compiler identification strings.

### `startup.c`

- **Line 16** declares the six linker symbols as `uint32_t` objects.
- **Lines 22–40** weak aliases for the nine system handlers and eight device interrupts used by
  the labs.
- **Lines 44–67** the table: `section(".isr_vector"), used`, 16 + 82 entries — the STM32F405's
  count. Device entries are set with designated initialisers (`[16 + 28] = TIM2_IRQHandler`);
  every entry *not* named is **0**. An enabled interrupt with a zero vector does not hang: the
  core tries to branch to address 0 without the Thumb bit, takes a fault and arrives in
  `HardFault_Handler`, i.e. `Default_Handler` (verified under QEMU by pending IRQ 54). On a
  real STM32F446 the table is also 15 entries short (IRQ 82–96); a startup file for the board
  must cover them, as the worked example does.
- **Lines 69–83** `Reset_Handler`: copy, clear, `main`, `semihost_exit(rc)`, loop. No
  `SystemInit`: the kit runs from the reset clock and never moves the vector table.
- **Lines 87–92** `Default_Handler`: prints through semihosting and exits with status 70, so an
  unexpected exception fails a test immediately instead of timing out.

### `semihost.h`

- **Lines 20–31** `semihost_call`: the two `register … __asm__("r0")` declarations pin C
  variables to the registers the protocol requires; the inline assembly is the single
  instruction `bkpt 0xAB`; `"+r"(r0)` declares `r0` as input *and* output; the `"memory"`
  clobber tells the compiler the host reads memory through the pointer in `r1`.
- **Lines 34–37** `semihost_write0`: operation `0x04`, `r1` points to a NUL-terminated string.
- **Lines 40–44** `semihost_exit`: operation `0x20` (`SYS_EXIT_EXTENDED`) with a two-word block
  `{ADP_Stopped_ApplicationExit, code}`; QEMU terminates with `code` as its exit status.
- **Lines 22–24** with `-DNO_SEMIHOSTING` the call compiles to nothing — mandatory for a board
  running without a debugger.

`qemu.mk` holds the flags: `-ffreestanding -fno-builtin -nostdlib … -lgcc`, and
`-serial null -serial stdio` so that the *second* UART of the model (USART2) is your terminal.

## Worked example

Goal: build an image from an empty directory with our own linker script and startup code, run
it, and account for every byte. Everything is in
[`examples/01-from-scratch/`](examples/01-from-scratch/); the only borrowed files are the
kit's `semihost.h` and `uart_console.h`.

**1. Build.** `make` runs four commands; nothing is hidden in an included file:

```text
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -I<kit> -c startup.c -o build/startup.o
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -O1 -g3 -ffreestanding -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -I<kit> -c main.c -o build/main.o
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -nostdlib -T minimal.ld -Wl,--gc-sections -Wl,-Map=build/minimal.map build/startup.o build/main.o -lgcc -o build/minimal.elf
arm-none-eabi-objcopy -O binary build/minimal.elf build/minimal.bin
```

**2. Run.** `make test` starts
`qemu-system-arm -M netduinoplus2 -display none -monitor none -serial null -serial stdio -semihosting-config enable=on,target=native -kernel build/minimal.elf`:

```text
from-scratch image: reset -> Reset_Handler -> main
  vector[0] (initial MSP)   = 0x20020000
  vector[1] (reset vector)  = 0x080001F5
  _sidata  (.data in flash) = 0x08000864
  _sdata                    = 0x20000000
  _edata                    = 0x20000004
  _sbss                     = 0x20000004
  _ebss                     = 0x2000000C
  _estack                   = 0x20020000
  MSP inside main           = 0x2001FFD0
  &g_boot_magic (.data)     = 0x20000000
  g_boot_magic              = 0xC0FFEE42
  &g_zeroed (.bss)          = 0x20000008
  g_zeroed                  = 0x00000000
  k_table (.rodata)         = 0x08000854
  SysTick_Handler ran 10 times through vector 15
PASS
```

`main` was reached, so vectors 0 and 1 are right. `g_boot_magic` holds its initialiser although
it lives in RAM, so the copy ran. `SysTick_Handler` counted, so the strong definition in
`main.c` replaced the weak alias in slot 15. MSP is 48 bytes below `_estack`: the frames of
`Reset_Handler` and `main`.

**3. Sizes and sections** (`make inspect`):

```text
   text	   data	    bss	    dec	    hex	filename
   2148	      4	      8	   2160	    870	build/minimal.elf

Idx Name            Size      VMA       LMA       File off  Algn  Flags
  0 .isr_vector     000001c4  08000000  08000000  00001000  2**2  CONTENTS, ALLOC, LOAD, READONLY, DATA
  1 .text           0000038c  080001c4  080001c4  000011c4  2**2  CONTENTS, ALLOC, LOAD, READONLY, CODE
  2 .rodata         00000314  08000550  08000550  00001550  2**2  CONTENTS, ALLOC, LOAD, READONLY, DATA
  4 .data           00000004  20000000  08000864  00002000  2**2  CONTENTS, ALLOC, LOAD, DATA
  5 .bss            00000008  20000004  08000868  00002004  2**2  ALLOC
```

Check the arithmetic by hand. `size` calls everything read-only "text":
$\texttt{0x1C4} + \texttt{0x38C} + \texttt{0x314} = \texttt{0x864} = 2148$. The table is
$113 \times 4 = 452 = \texttt{0x1C4}$ bytes, so `.text` starts at `0x080001C4`. The `.data`
image follows the last flash section:
$\texttt{0x08000000} + \texttt{0x864} = \texttt{0x08000864}$, which is `_sidata` in the
program's own output. Only `.data` has VMA ≠ LMA. `.bss` has the flag `ALLOC` without
`CONTENTS`: address space, no bytes. The LMA column of `.bss` is meaningless.

**4. Symbols** (`nm -n`, excerpt):

```text
08000000 R g_vectors
080001c4 T Default_Handler
080001c4 W HardFault_Handler
080001c4 W PendSV_Handler
080001e4 W SystemInit
080001f4 T Reset_Handler
080002f8 T SysTick_Handler
08000308 T main
08000854 R k_table
08000864 A _sidata
20000000 D _sdata
20000000 D g_boot_magic
20000004 D _edata
20000004 b g_ticks
20000008 B g_zeroed
2000000c B _ebss
```

The weak handlers share `Default_Handler`'s address; `SysTick_Handler` is `T` (strong) at its
own. `g_boot_magic` sits exactly at `_sdata`.

**5. The bytes that would be flashed.** `minimal.bin` is 2152 bytes = 2148 + 4. Its start, as
32-bit little-endian words (`od -A x -t x4`), and the verdict of the host-side reset model in
[`examples/04-image-check/`](examples/04-image-check/) (`make run` there):

```text
000000 20020000 080001f5 080001c5 080001c5
000010 080001c5 080001c5 080001c5 00000000

image   : ../01-from-scratch/build/minimal.bin, 2152 bytes
target  : flash 0x08000000 + 524288 bytes, RAM 0x20000000 + 131072 bytes
at reset: MSP = 0x20020000, PC = 0x080001F4, Thumb bit set
vectors : 9 handlers in system entries 2..15, all Thumb addresses inside the image
verdict : OK
```

`imgcheck` is a *model*: about a hundred lines of portable C that apply the reset rule of
section 2 to a file and check that the table is plausible. It is not the processor, but it
catches a swapped entry, a missing Thumb bit or a wrong link address on the build machine,
before any hardware is involved. `make run-bin` boots this same file under QEMU by placing it at
`0x08000000` with `-device loader,file=build/minimal.bin,addr=0x08000000`; the output is
identical to step 2.

**6. The reset handler as the CPU sees it** (`make disasm`, excerpt). The linker symbols have
become constants in the function's literal pool:

```text
080001f4 <Reset_Handler>:
 80001f4:	b500      	push	{lr}
 80001f8:	f7ff fff4 	bl	80001e4 <SystemInit>
 8000212:	f853 1b04 	ldr.w	r1, [r3], #4
 8000216:	f842 1b04 	str.w	r1, [r2], #4
 800023e:	f000 f863 	bl	8000308 <main>
 800024c:	beab      	bkpt	0x00ab
 8000250:	20000000 	.word	0x20000000
 8000254:	20000004 	.word	0x20000004
 8000258:	08000864 	.word	0x08000864
```

The first instruction is a `push` — legal only because the core already loaded SP.
`ldr`/`str` with post-increment is the copy loop. `0x20000000`, `0x20000004`, `0x08000864` are
`_sdata`, `_edata`, `_sidata`.

**7. Watching it happen.** Terminal 1: `make gdb-server` (QEMU with `-S -gdb tcp::3333`).
Terminal 2: `gdb-multiarch build/minimal.elf`, then the commands shown. Real session:

```text
(gdb) target remote :3333
Reset_Handler () at startup.c:83
(gdb) info registers sp pc xpsr
sp             0x20020000          0x20020000
pc             0x80001f4           0x80001f4 <Reset_Handler>
xpsr           0x41000000          1090519040
(gdb) x/4xw 0x08000000
0x8000000 <g_vectors>:	0x20020000	0x080001f5	0x080001c5	0x080001c5
(gdb) print/x g_boot_magic
$1 = 0x0
(gdb) break main
(gdb) continue
Breakpoint 1, main () at main.c:40
(gdb) print/x g_boot_magic
$2 = 0xc0ffee42
(gdb) x/1xw 0xE000ED08
0xe000ed08:	0x08000000
```

At reset `g_boot_magic` is 0 (QEMU's blank RAM; arbitrary on silicon). At `main` it is
`0xC0FFEE42`: you have observed the `.data` copy. The last line is `SCB->VTOR`, written by
`SystemInit`.

## Common mistakes

1. **Vector table garbage-collected or not first.**
   *Symptom:* no output at all; QEMU aborts with `Lockup: can't escalate 3 to HardFault`; on a
   board the debugger shows PC at a nonsense address immediately after reset.
   *Cause:* missing `KEEP` with `--gc-sections`, a missing section attribute (the table went to
   `.rodata`), or `.isr_vector` not the first output section.
   *Fix:* `KEEP(*(.isr_vector))` first in `FLASH`; `__attribute__((section(".isr_vector"), used))`.
   *Catch it earlier:* an `ASSERT` on the table's address and size in the script; look at the
   first two words of the `.bin` (`od -A x -t x4 -N 8`); run an image checker in the build.

2. **`_sidata` defined with `ADDR` instead of `LOADADDR`, or `.data` without `AT>`.**
   *Symptom:* initialised globals read as zero or garbage after a power cycle, yet look right
   when the image is loaded through a debugger or run as an ELF under QEMU (both write the
   segment straight into RAM). With LMA in RAM, `objcopy -O binary` produces a file of hundreds
   of megabytes.
   *Cause:* the initial values are not stored in flash, or the loop copies RAM onto itself.
   *Fix:* `> RAM AT> FLASH` and `_sidata = LOADADDR(.data);`.
   *Catch it earlier:* in `objdump -h`, `.data` must show a RAM VMA and a flash LMA; test by
   booting the `.bin`, not the ELF; fail the build if the `.bin` exceeds the flash size.

3. **Using a linker symbol's value instead of its address.**
   *Symptom:* a fault inside `Reset_Handler`, or a copy to a wild address that corrupts RAM.
   *Cause:* `uint32_t *dst = (uint32_t *)_sdata;` reads the word stored at `_sdata`.
   *Fix:* `&_sdata`; or declare `extern uint32_t _sdata[];` so that the bare name *is* the
   address.
   *Catch it earlier:* never cast in this code — without the cast the compiler rejects the
   assignment; disassemble `Reset_Handler` once and check the literal pool.

4. **Input-section patterns that miss `-ffunction-sections`/`-fdata-sections` names.**
   *Symptom:* some initialised variables are zero although the copy loop is correct; the map
   file shows output sections you never wrote, such as `.data.g_samples`.
   *Cause:* the script says `*(.data)`; the objects contain `.data.<name>`; the orphans lie
   outside `_sdata…_edata`.
   *Fix:* `*(.data .data.*)`, `*(.bss .bss.*)`, `*(.text .text.*)`, `*(.rodata .rodata.*)`.
   *Catch it earlier:* link with `-Wl,--orphan-handling=warn` (after listing the debug
   sections you accept), and read `objdump -h` after changing a script.

5. **A misspelled handler name.**
   *Symptom:* the interrupt fires and the program lands in `Default_Handler` (or hangs there);
   your handler is never called although it is "defined".
   *Cause:* `Systick_Handler`, `USART2_IRQHandler` vs `USART2_Handler`: the weak alias in the
   table was never overridden.
   *Fix:* copy the name from the startup file.
   *Catch it earlier:* `nm image.elf | grep -i systick` must show `T`, not `W`; make
   `Default_Handler` report which exception arrived (read IPSR) instead of spinning silently.

6. **Hard-float code with the FPU disabled; mixed float ABIs.**
   *Symptom:* HardFault at the first floating-point instruction — sometimes inside a function
   that contains no float maths, because the compiler saved FPU registers in its prologue. Or a
   link error `uses VFP register arguments, … does not`.
   *Cause:* `-mfloat-abi=hard` without setting CP10/CP11 in `SCB->CPACR`; objects or libraries
   built with different `-mfloat-abi`.
   *Fix:* enable the FPU in `SystemInit`; use one set of `-mcpu/-mfpu/-mfloat-abi` flags for
   every compile and for the link.
   *Catch it earlier:* a fault handler that prints the fault status (NOCP bit); a single
   `ARCH` variable in the Makefile used for both compiling and linking.

7. **Semihosting left in firmware that runs without a debugger.**
   *Symptom:* works while debugging, HardFaults or hangs after power-cycling the bare board.
   *Cause:* `BKPT 0xAB` with no debugger to handle it.
   *Fix:* build releases with `-DNO_SEMIHOSTING` (or route output through a UART).
   *Catch it earlier:* `objdump -d image.elf | grep -c bkpt` in the release build must print 0;
   test at least once with the probe disconnected.

8. **Stack and heap or `.bss` collide.**
   *Symptom:* variables change "by themselves"; crashes that move when unrelated code changes.
   *Cause:* nothing separates the descending stack from what lies below it.
   *Fix:* reserve a stack size in the linker script and assert on it; check in `_sbrk`.
   *Catch it earlier:* fill the stack with a pattern at startup and measure the high-water mark
   (exercise 8); chapter [4.09](../09-watchdogs-and-fault-handling/README.md) covers making an
   overflow fault.

## In industry

- **Vendor startup packages.** ST ships, per device, an assembly startup file
  (`startup_stm32f446xx.s`), `system_stm32f4xx.c` with `SystemInit`, and a linker script;
  STM32CubeIDE generates the same trio. They contain exactly what this chapter built, plus
  `__libc_init_array`. Professionals read and modify these files — to add a bootloader offset,
  a `.noinit` region, a second RAM bank — rather than treat them as magic.
- **CMSIS** standardises the names (`Reset_Handler`, `SystemInit`, `SystemCoreClock`,
  `<Peripheral>_IRQHandler`) so that an RTOS port can hook in by name: FreeRTOS's Cortex-M port
  expects its `vPortSVCHandler`, `xPortPendSVHandler` and `xPortSysTickHandler` to be mapped
  onto `SVC_Handler`, `PendSV_Handler` and `SysTick_Handler`, usually with three `#define`s in
  `FreeRTOSConfig.h`.
- **Zephyr** generates its linker script from templates and the devicetree, and its reset code
  (`arch/arm/core/cortex_m/`) performs the same data copy and BSS clear before starting the
  kernel. The Rust `cortex-m-rt` crate does the same with a `link.x` script and a `Reset`
  function. Different languages, identical first hundred instructions.
- **Bootloaders** place a second image, with its own vector table, at a higher flash address;
  the application's linker script changes `ORIGIN` and its `SystemInit` sets `VTOR`
  (chapter 4.15).
- **Release engineering** runs on the artefacts of section 8: flash and RAM budgets enforced
  in CI from `size` and the map file, image CRCs or signatures appended after linking,
  `.hex` files for the factory, the ELF archived for decoding field crash dumps with GDB.
- **Safety standards** put requirements on this code: startup self-tests of RAM, flash CRC and
  CPU registers (as in IEC 60730 class B appliances) run from the reset handler before `main`.
- **Tools you will meet:** OpenOCD, pyOCD, SEGGER J-Link with its GDB server, STM32CubeProgrammer,
  the `stlink` tools, `probe-rs`; Ozone or an IDE on top of GDB; `puncover` and `bloaty` for
  size analysis.

## Reading the documentation

The numbers in a linker script and the layout of a vector table are not folklore; each comes
from a specific document. Practise finding them.

- **How reset works; the vector table layout.** *ARMv7-M Architecture Reference Manual*
  (Arm DDI 0403), part B "System Level Architecture", chapter "System Level Programmers'
  Model": sections "Reset behavior" and "The vector table". The pseudocode function `TakeReset`
  is the authoritative version of section 2 of this chapter. A shorter treatment is in ST's
  *PM0214* (STM32 Cortex-M4 programming manual), section "Exception model".
- **How much flash and RAM, and where.** *DS10693* (STM32F446xC/E datasheet): the "Memory
  mapping" figure gives region addresses; the ordering-information table decodes the part
  number suffix into flash size. *RM0390* (STM32F446 reference manual), chapter "Memory and
  bus architecture": memory map, the SRAM1/SRAM2 split, and "Boot configuration" for the BOOT
  pins and the aliasing at address 0. Cross-check with `FLASH_BASE`, `SRAM1_BASE` and
  `SRAM2_BASE` in `third_party/cmsis/device-stm32f4/stm32f446xx.h`.
- **Interrupt numbers and names.** RM0390, chapter "Interrupts and events", the vector table
  for STM32F446xx: position *k* in that table is IRQ *k*, entry 16 + *k*. The same numbers are
  the `IRQn_Type` enum in `stm32f446xx.h` — grep the header rather than trusting memory.
- **Core registers** (`VTOR`, `CPACR`, `AIRCR`, SysTick): PM0214, chapter "Core peripherals";
  offsets are in `third_party/cmsis/core/core_cm4.h` (`SCB_Type`).
- **Clock and flash wait states.** RM0390, chapters "Reset and clock control (RCC)" and
  "Embedded Flash memory interface" (the table relating CPU frequency to latency).
- **Linker scripts.** The GNU ld manual, chapter "Linker Scripts": read "Basic Linker Script
  Concepts" and "Simple Linker Script Example" in full once, then use "MEMORY Command",
  "Output Section LMA", "Input Section and Garbage Collection" (`KEEP`), "Builtin Functions"
  (`ADDR`, `LOADADDR`, `ALIGN`, `SIZEOF`, `ORIGIN`, `LENGTH`) and "Orphan Sections" as
  reference.
- **Compiler flags.** GCC manual: "Options Controlling C Dialect" (`-ffreestanding`),
  "Options for Linking" (`-nostdlib`, `-nostartfiles`, and the paragraph on needing `-lgcc`),
  "ARM Options" (`-mcpu`, `-mthumb`, `-mfloat-abi`, `-mfpu`), and "Language Standards
  Supported by GCC" for the `memcpy` requirement. Ask the toolchain itself:
  `arm-none-eabi-gcc -print-multi-lib`, `-print-libgcc-file-name`, `-v`.
- **newlib's stubs.** The newlib C library documentation, chapter "System Calls" (also called
  "Syscalls"): the list of functions a port must supply, with reference implementations.
- **Semihosting.** Arm's *Semihosting for AArch32 and AArch64* specification: operation
  numbers and parameter blocks.
- **What the emulator models.** The kit's
  [README](../../../firmware-labs/common/qemu-stm32f4/README.md) for observed behaviour;
  QEMU's source (`hw/arm/stm32f405_soc.c`, `hw/arm/armv7m.c`) is the reference when the two
  disagree.

## Practical lab

In [`lab.md`](lab.md) you write the linker script and startup code for a *different* chip —
a Cortex-M3 with flash at address 0 and half the RAM, emulated by QEMU's `lm3s6965evb` — from
a starter that merely links. The provided test boots your raw binary, checks the layout from
the inside, then scribbles over `.data` and `.bss` and restarts the program to prove that your
startup code, not QEMU's zero-filled RAM, initialises them. `make test` fails on the starter.

## Exercises

Eleven exercises, from explaining the reset sequence to a table-driven startup for two RAM
regions and a stack high-water monitor: [`exercises.md`](exercises.md). Worked solutions are
kept separately in `solutions/` — attempt each exercise before opening that directory.

## Knowledge check

[`quiz.yaml`](quiz.yaml) — 14 questions. Run `eng quiz tb-4-02-bare-metal-programming-and-startup`.
Spaced-repetition cards are in [`flashcards.yaml`](flashcards.yaml).

## Interview questions

Model answers are in [`interview.yaml`](interview.yaml); answer aloud before reading them.

1. Walk me through everything that happens between power being applied to a Cortex-M
   microcontroller and the first line of `main()`.
2. What are `.data` and `.bss`, where do they live on a microcontroller, and what would you
   observe if the startup code skipped each of them?
3. Explain load address versus run address. How do you express the difference in a GNU linker
   script, and how do you check it in the built image?
4. How does an interrupt handler get "installed" on a Cortex-M when you just define a function
   called `USART2_IRQHandler`? What happens if you misspell the name?
5. You build with `-ffreestanding -nostdlib` and the link fails with undefined references to
   `memcpy` and `__aeabi_uldivmod`. You never called either. Explain, and fix it.
6. Your firmware works when started from the debugger but does nothing after a power cycle.
   What are your hypotheses and how do you test each?
7. What is inside an ELF file, and which parts of it end up in the microcontroller's flash?
   Why would a 2 KiB program produce a 400 MB `.bin`?
8. You want `printf` on a board with 32 KiB of flash. What are your options and their costs?
9. Why is bit 0 of every entry in a Cortex-M vector table set, and what happens if it is not?

## Summary

- Bare metal means no loader, no C runtime and no OS: the image must contain everything that
  makes C work.
- At reset a Cortex-M loads MSP from word 0 and PC from word 1 of the vector table (bit 0 of
  the vector becomes the Thumb bit) and starts in privileged Thread mode. Because the stack is
  valid from the first instruction, startup code can be C.
- `.data` has a run address in RAM and a load address in flash; `Reset_Handler` copies it.
  `.bss` has no bytes in the image; `Reset_Handler` zeroes it. Emulators with zero-filled RAM
  hide a missing `.bss` loop.
- A linker script states what memory exists (`MEMORY`), which input sections go into which
  output sections and where (`SECTIONS`, `> RAM AT> FLASH`), and exports addresses as symbols
  (`_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss`, `_estack`). `KEEP` protects the vector
  table from `--gc-sections`; `ALIGN` keeps word loops valid; `ASSERT` turns layout rules into
  link errors.
- The vector table is a `const` array placed by a section attribute. Weak aliases give every
  entry a default; defining a function with the right name overrides it.
- `-ffreestanding -nostdlib` removes the C library but not the compiler's calls to `memcpy`,
  `memset` and `libgcc`. `-mcpu`, `-mthumb` and `-mfloat-abi` must be identical for every
  compile and the link; hard float needs the FPU enabled in `CPACR`.
- newlib works on bare metal once `_write`, `_sbrk` and friends exist; measure what it costs.
  Semihosting is for the bench and the emulator, never for a board on its own.
- The ELF is a container; `objcopy` extracts the bytes that are flashed. `size`, `nm`,
  `objdump -h`, `readelf -l` and the map file answer every "where is it and why" question.
- GDB speaks the Remote Serial Protocol to a server — OpenOCD in front of an ST-LINK, or QEMU
  itself — so the same debugging session works with and without hardware.

## References

- Arm, *ARMv7-M Architecture Reference Manual* (DDI 0403), chapter "System Level Programmers'
  Model": sections "Reset behavior", "The vector table".
  <https://developer.arm.com/documentation/ddi0403/latest>
- Arm, *Procedure Call Standard for the Arm Architecture (AAPCS32)* — stack alignment;
  *Run-time ABI for the Arm Architecture* — the `__aeabi_*` helper functions;
  *Semihosting for AArch32 and AArch64*. Published at <https://github.com/ARM-software/abi-aa>.
- STMicroelectronics, *RM0390: STM32F446xx advanced Arm-based 32-bit MCUs — reference manual*,
  chapters "Memory and bus architecture", "Embedded Flash memory interface", "Reset and clock
  control (RCC)", "Interrupts and events". Product page: <https://www.st.com/en/microcontrollers-microprocessors/stm32f446re.html>
- STMicroelectronics, *DS10693: STM32F446xC/E datasheet* — memory mapping, reset and power
  control characteristics.
- STMicroelectronics, *PM0214: STM32 Cortex-M4 MCUs and MPUs programming manual* — exception
  model, core peripherals.
- STMicroelectronics, *UM1724: STM32 Nucleo-64 boards (MB1136) user manual* — on-board ST-LINK,
  virtual COM port.
- GNU Binutils, *The GNU linker (ld)* manual, chapter "Linker Scripts".
  <https://sourceware.org/binutils/docs/ld/>
- GNU Binutils manual (`objcopy`, `objdump`, `nm`, `size`, `readelf`).
  <https://sourceware.org/binutils/docs/binutils/>
- GCC manual: "Options for Linking", "Options Controlling C Dialect", "ARM Options",
  "Language Standards Supported by GCC". <https://gcc.gnu.org/onlinedocs/gcc/>
- GDB manual, appendix "GDB Remote Serial Protocol". <https://sourceware.org/gdb/current/onlinedocs/gdb/>
- *The Red Hat newlib C Library* documentation, chapter "System Calls" (cited by title).
- *OpenOCD User's Guide* (cited by title); source: <https://github.com/openocd-org/openocd>
- `stlink` open-source tools (`st-flash`, `st-util`): <https://github.com/stlink-org/stlink>
- QEMU source, `hw/arm/stm32f405_soc.c`, `hw/arm/armv7m.c`, `hw/arm/stellaris.c`:
  <https://github.com/qemu/qemu>
- Joseph Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed. —
  chapters on the reset sequence, exceptions and startup code.
- John R. Levine, *Linkers and Loaders* — sections, relocation, load versus run addresses.
- Elecia White, *Making Embedded Systems*, 2nd ed. — board bring-up and memory maps.
- Repository: [`firmware-labs/common/qemu-stm32f4/README.md`](../../../firmware-labs/common/qemu-stm32f4/README.md);
  `third_party/cmsis/device-stm32f4/stm32f446xx.h`; `third_party/cmsis/core/core_cm4.h`.
