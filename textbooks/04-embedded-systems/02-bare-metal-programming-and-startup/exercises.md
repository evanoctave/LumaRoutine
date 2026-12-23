---
id: tb-4-02-bare-metal-programming-and-startup-exercises
title: "Bare-metal programming and startup: exercises"
type: doc
domain: embedded
tags: [bare-metal, startup, linker-script, exercises]
difficulty: 3
status: draft
updated: 2026-12-22
---

# 4.02 — Exercises

Back to the [chapter](README.md). Write your answer down before you check it with a tool; where a
tool can check you, the exercise says which. Worked solutions live in `solutions/` — open that
directory only after an attempt.

Stars: ★ recall with understanding, ★★ apply, ★★★ build or debug, ★★★★ goes beyond the chapter.

## Exercise 1 — Reset, word by word (concept) ★

A colleague sends you the first five words of a `.bin` for a Cortex-M4, to be programmed at the
start of flash (`0x08000000`):

```text
000000 20018000 08000291 080002e5 080002e5
000010 080002e4
```

1. What are MSP and PC when the first instruction is about to execute? At which address is that
   instruction, and in which execution mode and privilege level does it run?
2. How much RAM does the person who linked this image believe starts at `0x20000000`, assuming
   the usual definition of the initial stack pointer?
3. One of the five words is wrong. Which one, when would you notice, and what would the
   processor do at that moment?
4. Why can the function at the reset vector be written in C on this architecture?

## Exercise 2 — Where does it go? (predict) ★

For each object below, name the section it lands in and say how many bytes it costs in flash and
in RAM. Assume a 32-bit target, `-fdata-sections`, and that every object survives into the image.
Then total the flash and RAM cost.

```c
#include <stdint.h>
const uint32_t a = 5;
uint32_t b = 0;
static uint32_t c = 7;
char msg[] = "hello";
const char *p = "world";
const char *const q = "again";
static uint32_t d;
uint8_t big_zero[1000] = {0};
uint8_t big_one[1000] = {1};
uint32_t f(void) { static uint32_t e = 1; uint32_t g = 2; e += g; c++; d++; return e + c + d; }
```

Check with `arm-none-eabi-objdump -h` on the object file.

## Exercise 3 — Three ways to start wrong (predict) ★★

The console is a UART that works regardless of the startup code.

```c
uint32_t boots_data = 100;
uint32_t boots_bss;
__attribute__((section(".noinit"))) uint32_t boots_noinit;

int main(void)
{
    boots_data++;
    boots_bss++;
    boots_noinit++;
    print3(boots_data, boots_bss, boots_noinit);
    request_system_reset();          /* warm reset: power stays on */
}
```

The linker script places `.noinit` in RAM outside the `.data` and `.bss` boundary symbols.
Describe what the first three lines of output look like after a cold power-up, in each case:

1. correct startup code, real hardware;
2. the `.data` copy loop is missing, real hardware;
3. the `.bss` zero loop is missing, real hardware;
4. the `.bss` zero loop is missing, QEMU.

Where a value cannot be known, say what it depends on.

## Exercise 4 — Linker arithmetic (analysis) ★★

The script is the one in [`examples/01-from-scratch/minimal.ld`](examples/01-from-scratch/minimal.ld),
with `FLASH` reduced to 64 KiB and `RAM` to 20 KiB. The inputs, each with 4-byte alignment, are:

| Input | Size in bytes |
|---|---|
| `.isr_vector` | `0x188` |
| `.text` | `0x1A38` |
| `.rodata` | `0x2F1` |
| `.data` | `0x4D` |
| `.bss` | `0x1201` |

Compute `_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss`, `_estack`, the size of the file
`objcopy -O binary` produces, the three numbers `size` prints under `text`, `data` and `bss`, and
the number of RAM bytes left between `_ebss` and the initial stack pointer. How large would the
`.bin` be if someone deleted `AT> FLASH` from the `.data` statement and the `ASSERT`s did not
stop the link?

## Exercise 5 — What will the linker ask for? (predict) ★★

```c
#include <stdint.h>
struct frame { uint8_t raw[512]; };
uint32_t f1(uint32_t a, uint32_t b) { return a / b; }
uint64_t f2(uint64_t a, uint64_t b) { return a % b; }
float    f3(float a, float b)       { return a * b; }
float    f4(float a)                { return a * 0.1; }
void     f5(struct frame *d, const struct frame *s) { *d = *s; }
uint64_t f6(uint64_t a, uint64_t b) { return a + b; }
```

The file is compiled with `-std=c11 -O2 -ffreestanding`. For each function, list the external
routines the object file references under each of these flag sets:

1. `-mcpu=cortex-m4 -mthumb` (soft float);
2. `-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16`;
3. `-mcpu=cortex-m0 -mthumb`.

For every reference, say which library supplies it and what you add to a `-nostdlib` link to
satisfy it. Check with `arm-none-eabi-objdump -dr`.

## Exercise 6 — The image that does nothing (debugging) ★★★

[`examples/05-broken-startup/`](examples/05-broken-startup/) holds a correct `main.c`, a linker
script and a startup file. `make test` fails. There are **four independent defects** in the
linker script and startup file together.

Rules: do not copy a working script or startup over them and do not compare line by line with
another one. Find each defect from evidence: `make inspect`, the map file,
`arm-none-eabi-objdump`, GDB against QEMU (`-S -gdb tcp::3333`). For each defect record the
symptom you saw, the observation that proved the cause, the smallest fix and one measure that
would have caught it before the image ever ran. Done when `make test` prints `PASS`.

## Exercise 7 — Two RAM regions, one reset handler (implementation) ★★★

Treat the STM32F446 RAM as two regions: SRAM1 (112 KiB at `0x20000000`) and SRAM2 (16 KiB at
`0x2001C000`). Starting from your own copy of the from-scratch example, write a linker script and
startup code such that:

- ordinary `.data`, `.bss` and the stack are in SRAM1;
- objects marked `section(".sram2_data")` are initialised from flash into SRAM2, and objects
  marked `section(".sram2_bss")` are zeroed there;
- the reset handler names no individual section: it walks a copy table and a zero table that the
  **linker script** writes into flash, so that adding a third region changes only the script;
- the link fails if less than 1 KiB of SRAM1 remains for the stack.

Acceptance: a `main` of your own checks, for at least one object of each of the four kinds, both
its value and that its address is in the intended region, and returns non-zero on any failure.
Include an initialised array whose size is not a multiple of 4.

## Exercise 8 — How deep did the stack go? (implementation) ★★★

Add stack measurement to a from-scratch image:

- the linker script reserves a stack of 2 KiB with a symbol at each end and refuses to link if
  static data reaches into it;
- startup code fills the unused part of that region with a pattern before `main`, without
  damaging anything that is live at that moment;
- `uint32_t stack_high_water(void)` returns the number of bytes ever used;
- a test recurses with a frame of at least 64 bytes to depth 10, shows that the mark rose by at
  least 640 bytes, then recurses to depth 3 and shows that it did not move.

In two or three sentences, state what this measurement can miss.

## Exercise 9 — The handler that exists but never runs (analysis) ★★★

The startup file defines `SysTick_Handler` as a weak alias of `Default_Handler`. For each case,
say what ends up in vector 15, or why the build fails:

1. `main.c` defines `void SysTick_Handler(void)`.
2. `main.c` defines `static void SysTick_Handler(void)`.
3. `tick.c` and `main.c` both define `void SysTick_Handler(void)`.
4. `tick.c`, which defines `SysTick_Handler` and `tick_init`, is archived into `libtick.a`; the
   link line is `startup.o main.o libtick.a`, and `main.c` calls nothing in `tick.c`.
5. As case 4, but `main` calls `tick_init()`.

Explain case 4 in terms of how the linker processes archives, give two fixes that do not require
editing `main.c`, and show the one-line check that would detect the problem in a build.

## Exercise 10 — A crash record that survives reset (design) ★★★

Field units occasionally reset. You want the code that detects a fatal error to leave a short
record (an error code, the faulting PC, a count) in RAM, reset the chip, and have the next boot
report it. There is no spare flash sector.

Design it. Cover: the linker-script and startup requirements; how the next boot distinguishes a
real record from the random contents of RAM after power-up, and from a record that was only half
written; what happens to the record after it has been reported; which kinds of reset or power
event lose it; and how you would test the logic without hardware. A prose design with the data
layout and the two functions' pseudocode is enough.

## Exercise 11 — Run a function from RAM (implementation) ★★★★

Some code must not execute from flash (for example, while that flash is being erased or written).
Extend a from-scratch image so that functions marked `section(".ramfunc")` are stored in flash,
copied to RAM at startup and executed there.

Acceptance: the program reads PC from inside the marked function and shows that it is in RAM;
the function is called once through a function pointer and once directly; `make inspect` shows
the section's VMA and LMA.

Then explain: (a) what extra code the linker inserted for the direct call and why it had to;
(b) why this alone is not enough to keep running during a flash erase if interrupts stay enabled.
