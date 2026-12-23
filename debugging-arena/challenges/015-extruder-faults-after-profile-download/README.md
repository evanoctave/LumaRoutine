---
id: dbg-015-extruder-faults-after-profile-download-readme
title: "The extruder that faults after a successful download"
type: challenge
domain: debugging
tags: [c, cortex-m, qemu, hardfault, serial-protocol, gdb, map-file]
difficulty: 5
status: draft
verified: "broken tree: make run ends in Default_Handler, make test fails; reference solution: make test passes; arm-none-eabi-gcc 13.2 and qemu-system-arm 8.2 on Linux. Not run on macOS or on a physical board."
updated: 2026-12-23
---

# The extruder that faults after a successful download

## Scenario

Firmware for the barrel heater of a small filament extruder (STM32F4). A host PC tool loads a
30-point heating profile over the serial link and presses start. This project runs the real
image under QEMU; the bytes the PC sent are replayed from `data/session.h`.

Bug report from the workshop:

> Since the PC tool was updated, the controller dies a moment after "start". The tool shows
> every frame acknowledged. The status lines before the download look normal. Power cycling and
> downloading again gives the same result every time. With the built-in default profile (no
> download) the unit runs for hours. The firmware has not been changed in months.

## What you observe

```
$ make run
extruder controller ready
t=50 step=0 set=22.0 temp=22.0 duty=0
t=100 step=0 set=22.0 temp=22.0 duty=0
host frame 1: ACK
host frame 2: ACK
host frame 3: ACK
host frame 4: ACK
host frame 5: ACK
host frame 6: ACK

[startup] unhandled exception -> Default_Handler
make: *** [Makefile:42: run] Error 70
```

`make test` fails.

## Your task

Find the root cause of the fault and repair the firmware so that it behaves as the headers in
`include/` describe, whatever the host sends.

## Rules

- You may edit the files in `src/`.
- Do not edit `include/`, `data/`, `kit/`, `tests/` or the Makefile.

## How to run

```
make                # build build/extruder.elf, build/extruder.map, build/test.elf
make run            # the scenario under QEMU
make test           # on-target checks
make gdb-server     # terminal 1: QEMU halted, listening on localhost:3333
gdb-multiarch build/extruder.elf      # terminal 2 (or arm-none-eabi-gdb)
(gdb) target remote :3333
make clean
```

Needs `arm-none-eabi-gcc`, `qemu-system-arm` and a gdb that understands Arm.

## What you will practise

- Taking a Cortex-M fault apart: the exception frame and where the core was going.
- Catching a memory corruption with a hardware watchpoint on an emulated target.
- Using the linker map to see what lives next to what.
