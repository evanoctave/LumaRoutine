---
id: tb-4-02-bare-metal-programming-and-startup-lab
title: "Lab: linker script and startup for a different chip"
type: lab
domain: embedded
tags: [bare-metal, startup, linker-script, qemu, lm3s6965]
difficulty: 3
status: draft
prerequisites: [tb-4-02-bare-metal-programming-and-startup]
next: []
verified: "starter fails and solutions/lab passes make test with arm-none-eabi-gcc 13.2 and QEMU 8.2 (-M lm3s6965evb) on Linux x86-64; not hardware-tested; not run on macOS"
updated: 2026-12-22
---

# Lab 4.02 — Linker script and startup for a different chip

Time: 1.5 to 3 hours. Back to the [chapter](README.md).

## Objective

Bring up a C environment on a chip the chapter did not use, and prove that your code, not the
emulator's zero-filled RAM, initialises it. You write two files: a linker script and a startup
file.

## Target

| | |
|---|---|
| Machine | QEMU `lm3s6965evb` (TI Stellaris LM3S6965) |
| Core | Cortex-M3, no FPU |
| Flash | 256 KiB at `0x00000000` |
| SRAM | 64 KiB at `0x20000000` |

Flash is at address 0 on this part, so the vector table needs no aliasing and 0 is a valid code
address.

## Setup

You need `arm-none-eabi-gcc`, `qemu-system-arm`, `make`, `python3` and a host C compiler (the
self-check builds the image checker from `examples/04-image-check`).

```bash
cd lab
make            # the starter builds
make test       # ...and fails: that is your starting point
```

Edit only `lab.ld` and `startup.c`. Read `test_main.c` and the `Makefile`; do not change them.
`lab.h` declares the one function your default handler must call. Do not copy the chapter's
script and startup files: type yours, and be able to say why each line is there.

## Requirements

1. `MEMORY` describes this chip.
2. The vector table is at the start of flash and survives `--gc-sections`. It covers all 16
   system entries and the device interrupts up to and including IRQ 7.
3. `SVC_Handler`, `PendSV_Handler`, `SysTick_Handler` and `UART0_IRQHandler` (IRQ 5 on this
   machine) can each be overridden by defining a function of that name. Every entry that has no
   definition of its own, including IRQ 7, ends in `Default_Handler`, which calls
   `lab_unhandled()`.
4. The script defines `_estack`, `_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss`. All section
   boundaries, and `_sidata`, are multiples of 4.
5. `.data` is stored in flash and runs from RAM; `.bss` is zeroed; `.rodata` stays in flash.
6. A variable in a section named `.noinit` is in RAM, outside both pairs of boundary symbols,
   and is never written by startup code.
7. The link **fails**, with a message you wrote, if less than 1 KiB of RAM remains for the stack.

## Tasks

1. Before editing, run `make inspect` on the starter and list, in your own notes, everything
   that is wrong. Predict which of the four checks will catch each item.
2. Write the linker script. After each change, read `make inspect` and `build/lab.map`.
3. Write the startup file.
4. Make all four checks pass.
5. Break your own solution, one change at a time, and record what each failure looks like:
   remove `KEEP`; replace `LOADADDR` with `ADDR`; delete the `.bss` loop; drop one reserved
   entry from the table. Restore each before the next.

## Acceptance criteria

- `make test` prints `ALL CHECKS PASSED`. Its four stages are: no loadable byte outside flash;
  a plausible vector table in the raw `.bin`; the run under QEMU (two entries, with `.data` and
  `.bss` deliberately overwritten in between, then an unhandled interrupt); and a link that must
  be refused.
- No warnings (`-Werror` is on).
- You can answer without looking: why does the test restart the program, what would it miss if
  it did not, and why is `.noinit` placed where you placed it?

## Debugging with GDB

Terminal 1: `make gdb-server`. Terminal 2: `gdb-multiarch build/lab.elf` (or
`arm-none-eabi-gdb`), then `target remote :3333`. Useful: `x/24xw 0x0`, `info registers`,
`break Reset_Handler`, `print/x $sp`, `x/8xw &_sdata`.

## Troubleshooting

| Symptom | Where to look |
|---|---|
| `Lockup: can't escalate 3 to HardFault` | the first two words of `build/lab.bin` (`od -A x -t x4 -N 8`) |
| `its load address is outside flash` | `MEMORY`, and which statements have `AT>` |
| `no result within 15 s` | reset loop or infinite loop; attach GDB and press Ctrl-C |
| `HardFault` reported through `lab_unhandled` (IPSR 3) | a vector entry in the wrong slot or missing |
| `.data` differs from its load image | copy loop bounds, `_sidata`, patterns that miss `.data.<name>` |
| `t_keep` did not survive | which symbols enclose `.noinit`; orphan sections in `objdump -h` |

## Extensions

- Replace the word-copy loops with a table-driven version (exercise 7) without breaking the test.
- Print the number of bytes of flash and RAM your image uses from the Makefile, and make the
  build fail above a budget you choose.
- Add a `HardFault_Handler` that reports the stacked PC (the exception frame is described in
  chapter [3.02](../../03-machine-level/02-arm-cortex-m-architecture/README.md)).

## Optional: on the real NUCLEO-F446RE (not physically validated)

Nothing in this part has been run on a board. Port your two files to the STM32F446RE: flash at
`0x08000000` (512 KiB), 128 KiB of SRAM, a Cortex-M4, and a table covering device interrupts
0 to 96. The test harness is specific to the Stellaris machine, so write your own `main` that
checks `.data`, `.bss` and `.noinit` and leaves a result you can read with GDB. Program it with
your probe's tool, then check the things QEMU cannot show: unplug and replug the board (does
`.data` still hold its values?), press the reset button (does `.noinit` survive?). Use 3.3 V
logic only if you connect anything to the pins.

## Reference solution

`solutions/lab/` holds one, run by `make test` in that directory. Open it after your own passes,
or after you have written down exactly what is stopping you.
