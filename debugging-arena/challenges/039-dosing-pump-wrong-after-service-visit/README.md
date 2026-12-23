---
id: dbg-039-dosing-pump-wrong-after-service-visit-readme
title: "The dosing pump that goes wrong after a service visit"
type: challenge
domain: debugging
tags: [c, bare-metal, cortex-m4, qemu, linker-script, gdb, stack-overflow]
difficulty: 4
updated: 2026-12-23
---

# The dosing pump that goes wrong after a service visit

## Scenario

A peristaltic dosing controller: Cortex-M4, no operating system. It doses on a schedule, keeps a
ring of the last 256 events in RAM and, on the service technician's request (`R` on the service
port), prints a report that the technician's laptop parses.

Field log, written by support:

> Three sites, same story since firmware 1.4: some hours or days after a visit, a pump delivers a
> wildly wrong volume and floods the tank. A power cycle cures it. 1.4 added the service report
> (field service asked for it) and raised the event history from 64 to 256 entries. Dosing code
> itself is unchanged since 1.2 and passed re-inspection. The build is warning-free and the image
> fits: 6 KiB of the 8 KiB RAM in `.bss`, and the linker script checks that stack space remains.

## What you observe

`make run` replays a morning, including one service request:

```text
dose 2.0 ml -> 3200 steps
dose 0.5 ml -> 800 steps
> R
=== DOSER SERVICE REPORT ===
uptime:      2580 s
calibration: 1600 steps/ml
delivered:   53898301.2 ml in 942880032 doses
...
crc B06A
dose 2.0 ml -> 397514680 steps
dose 0.5 ml -> 421501217 steps
```

`make test` runs a test image and lists the checks that fail.

## Your task

Find what changes the pump's state and fix it. The report's bytes are a contract with the service
laptop and must not change; the event ring keeps 256 entries.

## Rules

* You may edit the files in `src/` and `include/` (not `board.h`) and `linker.ld`.
* Do not edit the tests, the Makefile or `kit/`.
* The application gets 8 KiB of RAM, ending at `0x20002000`. The rest of the chip's SRAM belongs
  to the bootloader.

## How to run

```bash
make run          # reproduce under QEMU (netduinoplus2)
make test         # exit status 0 only when the defect is fixed
make size         # section sizes
make gdb-server   # QEMU halted, waiting on tcp::3333
# second terminal:
gdb-multiarch build/app.elf -ex 'target remote :3333'
make clean
```

Needs `arm-none-eabi-gcc`, `qemu-system-arm` and, for debugging, `gdb-multiarch`. Nothing here
has been run on a physical board.

## What you will practise

Hardware watchpoints on a target, reading a linker map and a linker script, and accounting for
every byte of a microcontroller's RAM.
