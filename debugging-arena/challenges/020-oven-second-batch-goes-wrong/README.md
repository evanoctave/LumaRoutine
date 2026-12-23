---
id: dbg-020-oven-second-batch-goes-wrong-readme
title: "The second batch of the day comes out scorched"
type: challenge
domain: debugging
tags: [c, firmware, cortex-m4, qemu, systick, software-timers, gdb, watchpoint]
difficulty: 5
updated: 2026-12-23
---

# The second batch of the day comes out scorched

## Scenario

A small oven cures composite parts in three temperature stages. The firmware (STM32F4 class,
Cortex-M4, no operating system, no heap) preheats the element gently to limit inrush current,
then runs the recipe: heat to each stage temperature, hold it, move on. A 1 kHz SysTick drives a
little software timer service. Here the board is QEMU and the chamber is a thermal model.

Hand-over note from the commissioning engineer:

> Every morning the first batch is perfect. The second one, loaded while the oven is still hot,
> came out scorched twice. The batch record shows a stage set point far above anything in the
> recipe. The recipe is `const`, lives in flash, and reads back unchanged. The operator trim is
> zero. If we let the oven cool completely between batches the problem does not occur, so for
> now we wait three hours. I suspected the thermocouple, then the trim arithmetic; neither.
> The bench run below does two batches back to back and shows it every time.

## What you observe

```console
$ make run
batch 1
preheat 25.0 C: ramped
  result: complete
  stage 1: set point 90.0 C (recipe 90.0), held 400 ms (recipe 400)
  stage 2: set point 120.0 C (recipe 120.0), held 600 ms (recipe 600)
  stage 3: set point 150.0 C (recipe 150.0), held 800 ms (recipe 800)
  peak chamber temperature 149.0 C
batch 2
preheat 131.8 C: warm
  result: complete
  stage 1: set point 90.0 C (recipe 90.0), held 400 ms (recipe 400)
  stage 2: set point 251.0 C (recipe 120.0), held 600 ms (recipe 600)
  stage 3: set point 150.0 C (recipe 150.0), held 800 ms (recipe 800)
  peak chamber temperature 249.0 C
```

```console
$ make test
...
SOME CHECKS FAILED
```

## Your task

Find what changes the set point, explain why it happens only for a batch started hot, and fix the
cause so that `make test` passes.

## Rules

* You may edit the files under `src/` except `src/main.c`, plus `include/heater.h` and
  `include/swtimer.h`.
* Do not edit `tests/`, `sim/`, `kit/`, `Makefile`, `src/main.c` or `include/oven_hw.h`.
* Keep the behaviour documented in the headers.

## How to run

Needs `arm-none-eabi-gcc`, `qemu-system-arm` (8.x) and `make`; for debugging, `gdb-multiarch`
(Debian/Ubuntu package) or `arm-none-eabi-gdb`. No hardware.

```sh
make            # build/oven.elf and build/oven.map
make run        # two batches
make test       # on-target tests in QEMU; exit status 0 when fixed
make debug      # terminal 1: QEMU halted, waiting for gdb on 127.0.0.1:3333
                # terminal 2: gdb-multiarch build/oven.elf -ex 'target remote 127.0.0.1:3333'
make clean
```

QEMU is run with `-icount`, so every run executes identically: an address you noted in one run is
valid in the next. None of this has been run on a physical board.

## What you will practise

* Hardware watchpoints on a bare-metal target, through an emulator's gdb server.
* Reading a stack address: what lives there now, and what else believes it owns it.
* Reasoning about lifetimes when an interrupt handler holds a pointer.
