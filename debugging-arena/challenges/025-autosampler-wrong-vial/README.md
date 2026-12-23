---
id: dbg-025-autosampler-wrong-vial-readme
title: "The autosampler that files a result under the wrong vial"
type: challenge
domain: debugging
tags: [c, bare-metal, cortex-m4, qemu, software-timers, motion-control, gdb]
difficulty: 5
status: draft
verified: "broken tree fails and reference solution passes `make test` with arm-none-eabi-gcc 13.2.1 under QEMU 8.2 (netduinoplus2) on Linux x86-64; not run on macOS or on a physical board; the mechanics are a software model"
updated: 2026-12-23
---

# The autosampler that files a result under the wrong vial

## Scenario

A bench autosampler turns a carousel to vial *N*, lowers a probe, reads, raises the probe and
moves on. The firmware is bare-metal C on a Cortex-M4: `src/motion.c` runs the moves,
`src/soft_timer.c` provides one-shot software timers, and move records come from a fixed block
pool (`kit/block_pool.h`) because the product has no heap.

From the service log:

> Customer reports, a few times a month, a result that clearly belongs to the neighbouring vial.
> Where we have the serial log, a "carousel timeout, sample skipped" line sits just before the
> bad result. A timeout by itself is expected now and then (the drive is stiff on some units)
> and the skip is the designed reaction. What is not designed is what happens next. Carousel
> bearings and encoder have been replaced on one unit, with no change. We measured how long the
> drive hangs on that unit and put the numbers into the bench model (`src/demo.c`): it
> reproduces on the first run.

## What you observe

```console
$ make run
...
t=1253 ms  sample 5: measured vial 5
t=1930 ms  sample 6: carousel timeout, sample skipped
t=2007 ms  sample 7: measured vial 6   <-- bench check: WRONG VIAL
t=2301 ms  sample 8: measured vial 8
...
run complete: 1 wrong vial(s), 1 skipped
make: *** [Makefile:41: run] Error 1
```

`make test` runs tests on the emulated target and currently fails.

## Your task

Explain how the firmware can believe the carousel has arrived when it has not, then fix the
cause. The promises made in `include/motion.h` and `include/soft_timer.h` are the specification.

## Rules

* You may edit `src/motion.c`, `src/soft_timer.c`, `include/motion.h`, `include/soft_timer.h`.
* Do not edit `src/demo.c`, `tests/`, `kit/`, `include/axis_hal.h` or the `Makefile`.

## How to run

```bash
make run          # the bench sequence in QEMU
make test         # exit status 0 only when the defect is fixed
make gdb-server   # QEMU halted, gdb port 3333 (GDB_PORT=... to change)
make clean
```

In a second terminal (on macOS the debugger is `arm-none-eabi-gdb`):

```bash
gdb-multiarch build/demo.elf -ex 'target remote :3333'
```

There is no sanitizer on the target. The linker map is written to `build/demo.map`.

## What you will practise

* Source-level debugging of firmware over a gdb remote connection.
* Conditional breakpoints that describe an impossible state.
* Object lifetime without a heap: pools, callbacks and software timers.
