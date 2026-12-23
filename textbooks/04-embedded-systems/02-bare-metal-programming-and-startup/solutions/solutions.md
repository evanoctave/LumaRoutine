---
id: tb-4-02-bare-metal-programming-and-startup-solutions
title: "Bare-metal programming and startup: worked solutions"
type: doc
domain: embedded
tags: [bare-metal, startup, linker-script, solutions]
difficulty: 3
status: draft
updated: 2026-12-22
---

# 4.02 — Worked solutions

Back to the [exercises](../exercises.md). The predicted link references, section placements and
addresses below were checked with `arm-none-eabi-gcc` 13.2; the source solutions run under QEMU
8.2 (`-M netduinoplus2`). Nothing was run on hardware.

| Exercise | Source files | Run |
|---|---|---|
| 6 | `ex06-fixed-startup/` | `make test` |
| 7 | `ex07-copy-table/` | `make test` |
| 8 | `ex08-stack-paint/` | `make test` |
| 11 | `ex11-ramfunc/` | `make test`, `make inspect` |

## Exercise 1

1. MSP = `0x20018000` (word 0; its two low bits are already zero). The reset vector is
   `0x08000291`: bit 0 goes to the T bit, so PC = `0x08000290` and the first instruction is
   there, in Thread mode, privileged, using MSP.
2. `0x20018000 - 0x20000000 = 0x18000` = 96 KiB.
3. Word 4, `0x080002E4`, the MemManage vector: bit 0 is clear. Nothing happens at reset, because
   only words 0 and 1 are read then. The defect shows the first time a MemManage exception is
   actually taken — which needs `MEMFAULTENA` set in `SCB->SHCSR`; while it is disabled the
   condition escalates to HardFault (vector 3, which is fine) and word 4 is never used. When it is
   taken, the core loads PC with T = 0 and the first handler instruction faults (INVSTATE), which
   escalates to HardFault. A defect like this can therefore ship unnoticed.
4. The hardware has loaded a valid stack pointer before the first instruction, so an ordinary
   function prologue works. The function must still not rely on static variables until it has
   initialised them.

## Exercise 2

| Object | Section | Flash | RAM |
|---|---|---|---|
| `a` | `.rodata.a` | 4 | 0 |
| `b = 0` | `.bss.b` | 0 | 4 |
| `c = 7` | `.data.c` | 4 | 4 |
| `msg` | `.data.msg` | 6 | 6 |
| `p` (the pointer) | `.data.p` | 4 | 4 |
| `"world"`, `"again"` | `.rodata.str1.4` | 14 (two 6-byte strings, 2 bytes of padding) | 0 |
| `q` | `.rodata.q` | 4 | 0 |
| `d` | `.bss.d` | 0 | 4 |
| `big_zero` | `.bss.big_zero` | 0 | 1000 |
| `big_one` | `.data.big_one` | 1000 | 1000 |
| `e` | `.data.e.0` | 4 | 4 |
| `g` | a register or the stack | 0 | no static storage |

Raw totals: flash 4 + 4 + 6 + 4 + 14 + 4 + 1000 + 4 = **1040** bytes; static RAM
`.data` 1018 + `.bss` 1008 = **2026** bytes, before the linker's alignment padding.

The two traps: `const char *p` is a *writable* pointer to constant characters, so the pointer is
in `.data`; and one non-zero element makes all of `big_one` cost flash, while `{0}` costs none.

## Exercise 3

1. Real hardware, correct startup: `101, 1, N+1`, then `101, 1, N+2`, `101, 1, N+3`. `.data` and
   `.bss` are re-initialised by every reset. `.noinit` starts from whatever RAM held at power-up
   (`N` unknown) and then counts, because nothing writes it and RAM stays powered across the
   reset.
2. No copy loop: `boots_data` is never set to 100. It starts at an arbitrary `M` and counts like
   `.noinit`: `M+1, 1, N+1`, then `M+2, 1, N+2`, ...
3. No zero loop: `101, K+1, N+1`, then `101, K+2, N+2`, ... with `K` arbitrary.
4. QEMU, no zero loop: RAM is zero-filled when the emulator starts, so the first line is
   `101, 1, 1`. After the reset request the emulator does not clear RAM, so under a system reset
   you would expect `101, 2, 2`: the missing loop is invisible on the first boot only. (This
   reset behaviour is a property of the model, not of the architecture; check it rather than
   rely on it.)

A warm reset is therefore the cheapest test that shows a missing initialisation loop, and a
power cycle is needed to show the arbitrary first values.

## Exercise 4

Lay the output sections end to end.

| Item | Calculation | Value |
|---|---|---|
| end of `.isr_vector` | `0x08000000 + 0x188` | `0x08000188` |
| end of `.text` | `+ 0x1A38` | `0x08001BC0` |
| end of `.rodata` | `+ 0x2F1 = 0x08001EB1`, then `ALIGN(4)` | `0x08001EB4` |
| `_sidata` | LMA of `.data` | `0x08001EB4` |
| `_sdata` | `ORIGIN(RAM)` | `0x20000000` |
| `_edata` | `0x4D` rounded up to `0x50` | `0x20000050` |
| `_sbss` | | `0x20000050` |
| `_ebss` | `0x1201` rounded up to `0x1204` | `0x20001254` |
| `_estack` | `0x20000000 + 20 * 1024` | `0x20005000` |

The `.bin` runs from `0x08000000` to the end of the `.data` image:
`0x1EB4 + 0x50 = 0x1F04` = **7940** bytes. `size` prints `text` = 392 + 6712 + 756 = **7860**,
`data` = **80**, `bss` = **4612**. RAM left: `0x20005000 - 0x20001254 = 0x3DAC` = **15788**
bytes.

Without `AT> FLASH`, `.data` has LMA `0x20000000` and the binary must span from `0x08000000` to
`0x20000050`: `0x18000050` = **402,653,264** bytes, about 384 MiB.

## Exercise 5

| Function | Cortex-M4 soft | Cortex-M4 hard | Cortex-M0 |
|---|---|---|---|
| `f1` | none (`udiv`) | none | `__aeabi_uidiv` |
| `f2` | `__aeabi_uldivmod` | `__aeabi_uldivmod` | `__aeabi_uldivmod` |
| `f3` | `__aeabi_fmul` | none (`vmul.f32`) | `__aeabi_fmul` |
| `f4` | `__aeabi_f2d`, `__aeabi_dmul`, `__aeabi_d2f` | the same three | the same three |
| `f5` | `memcpy` | `memcpy` | `memcpy` |
| `f6` | none (`adds`, `adc`) | none | none |

The `__aeabi_*` routines come from `libgcc`: add `-lgcc` after the objects. `memcpy` comes from a
C library (`-lc`) or from your own definition. `f4` is the trap: `0.1` is a `double`, so the
arithmetic is done in double precision, which the single-precision FPU cannot do. `0.1f` removes
all three calls on the hard-float build. `-Wdouble-promotion` reports this.

## Exercise 6

Work from the first thing that must be true: the first two words of flash.

**Defect 1: the vector table is discarded.** Symptom: QEMU aborts with a lockup message.
Evidence: `objdump -h` has no `.isr_vector` of any size and the dump of `0x08000000` shows
instructions, not `20020000`; the map file lists `.isr_vector` under *Discarded input sections*.
Fix: `KEEP(*(.isr_vector))`. Prevention: `ASSERT` on the table's address and size.

**Defect 2: `_sidata = ADDR(.data)`.** Symptom: the `FAIL:` lines for `g_calibration` and
`g_samples`. Evidence: `nm` shows `_sidata` at a `0x2000...` address although `objdump -h` shows
the LMA of `.data` in flash, so the loop copies RAM onto itself. Fix: `LOADADDR(.data)`.
Prevention: `ASSERT(_sidata < ORIGIN(RAM), "...")`.

**Defect 3: `*(.data)` does not match `.data.<name>`.** Symptom: the same wrong values even after
defect 2 is fixed. Evidence: `_sdata == _edata` in `nm`, and `objdump -h` shows output sections
named `.data.g_calibration` and `.data.g_samples` that no one wrote (orphans). Fix:
`*(.data .data.*)`. Prevention: `--orphan-handling=warn`; read `objdump -h` after editing a
script.

**Defect 4: three reserved words where there must be four.** Symptom: the data checks pass, then
the program stops in `Default_Handler` or in the wrong handler when SysTick fires. Evidence: the
table is 4 bytes short; in the dump, the entry at offset `0x3C` is not the address of
`SysTick_Handler` (every entry after the reserved block has moved down by one slot). Fix: four
zeros for entries 7–10. Prevention: designated initialisers (`[11] = SVC_Handler`) or an
assertion on the table size.

The order in which you meet the defects may differ; what matters is that each conclusion is
backed by an observation.

## Exercise 7

See `ex07-copy-table/`. The key statements:

```ld
    __copy_table_start = .;
    LONG(LOADADDR(.data))  LONG(ADDR(.data))  LONG(ADDR(.data) + SIZEOF(.data))
```

One record per region is `{load address, run start, run end}`; the zero table holds
`{start, end}`. The reset handler loops over records and over words. Points to check in your own
version: every region has its own `> REGION AT> FLASH`; each section ends on a multiple of 4; the
test verifies addresses as well as values (a mistyped section name produces an orphan that may
still read correctly under QEMU); the symbols are declared as arrays
(`extern const struct copy_record __copy_table_start[]`) so the name is the address.

## Exercise 8

See `ex08-stack-paint/`. The reset handler is itself running on the stack, so it paints only
from `_sstack` up to a margin below its own frame. The scan starts at the bottom and stops at
the first word that no longer holds the pattern.

What it misses: space that a function reserved but never wrote (a large array only partly used),
so a deeper call path later may go further than the mark suggests; a value written that happens
to equal the pattern; and any path the test did not execute, including the worst case of nested
interrupts. It is a measurement of what happened, not a bound on what can happen. It also does
not stop an overflow: a jump past `_sstack` corrupts `.bss` silently.

## Exercise 9

1. Vector 15 holds `main.c`'s function: a strong definition beats a weak one.
2. Vector 15 stays `Default_Handler`. A `static` function has internal linkage and cannot
   override anything; GCC warns that it is defined but not used.
3. The link fails with `multiple definition of 'SysTick_Handler'`: two strong definitions.
4. Vector 15 stays `Default_Handler`, with no diagnostic. The linker extracts an archive member
   only to resolve a symbol that is undefined at the moment the archive is scanned.
   `SysTick_Handler` is already defined (weakly) by `startup.o`, so `tick.o` is never pulled in.
5. `tick_init` is undefined, so `tick.o` is extracted; it brings its strong `SysTick_Handler`,
   which replaces the weak one.

Fixes without editing `main.c`: put `tick.o` on the link line directly, or wrap the library in
`-Wl,--whole-archive libtick.a -Wl,--no-whole-archive`. Adding `-Wl,-u,SysTick_Handler` while
`startup.o` still precedes the archive does *not* help: the weak definition satisfies the
reference before the archive is reached.

Check in the build: `arm-none-eabi-nm image.elf | grep ' T SysTick_Handler$'` must match; `W`
means the default is still installed.

## Exercise 10

**Placement.** A `.noinit (NOLOAD)` output section in RAM, outside `_sdata.._edata` and
`_sbss.._ebss`, and not in the stack region or the heap. Nothing in startup writes it, and it
must be declared without an initialiser. A bootloader, if present, must leave the same range
alone.

**Record.**

```c
struct crash_record { uint32_t magic, code, pc, count, check; };
```

`check` is a CRC (or at least the bitwise complement of a sum) over the other four words. Random
RAM matches both a 32-bit magic value and a 32-bit check with negligible probability.

**Writer.** Set `magic` to 0; write `code`, `pc`, `count`; compute and write `check`; execute a
`DMB`; write `magic` last; `DSB`; request the reset through `SCB->AIRCR` (CMSIS
`NVIC_SystemReset`). A reset in the middle leaves `magic` or `check` invalid. The writer must use
as little stack as possible and no heap, because either may be what failed.

**Reader** (early in `main`): if `magic` and `check` are valid, copy the record to ordinary
variables, then invalidate `magic` so it is reported once. Keep `count` separately if it must
accumulate, and cap the reboot rate so that a crash at every boot does not become a reset storm.

**Lost by:** power removal or brown-out below the RAM retention voltage, low-power modes that
switch SRAM off, and anything that reuses the range (a factory ROM bootloader, a debugger's
flash loader). The reset-cause flags in `RCC->CSR` say whether the last reset was a power-on
reset; use them in addition to the check word, not instead of it.

**Test.** Put the validate/write/invalidate logic in a portable file that takes a pointer to the
record, and test it on the host: random contents, every partially written state in the writer's
order, a single flipped bit. Under QEMU, the chapter lab's restart technique checks that startup
leaves the section alone.

## Exercise 11

See `ex11-ramfunc/`. `.ramfunc` is a second `.data`: `> RAM AT> FLASH` plus one more copy loop,
followed by `DSB` and `ISB` before the first call. Output from `make inspect` (excerpt):

```text
  2 .ramfunc        00000020  20000000  08000334  ...
08000280 t __sum_from_ram_veneer
20000000 t sum_from_ram
```

(a) A Thumb `BL` reaches about ±16 MiB. From `0x08000000` to `0x20000000` is far more, so the
linker redirects the direct call to a *veneer* in flash that loads the full address into PC
(`ldr.w pc, [pc]` followed by the word `0x20000001`). A call through a pointer already holds the
full address and needs none. A consequence: a RAM function called directly still passes through
flash on the way in, and any function *it* calls that lives in flash is fetched from flash.

(b) An interrupt taken during the erase fetches its vector from the table in flash and then runs
a handler that is also in flash. Either fetch stalls until the flash operation ends, which can be
far longer than the interrupt can tolerate. To keep servicing interrupts you must also move the
vector table (and set `VTOR`), the handlers, and everything they call or read — including
constants and `libgcc` helpers — to RAM; otherwise disable those interrupts for the duration.
