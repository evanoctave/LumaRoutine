---
id: kb-moc-procedures
title: "Map of content: procedures"
type: moc
domain: debugging
tags: [procedure, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [procedures map, bench procedures]
sources: [tb-3-09-debugging-tools-and-methodology, tb-5-15-hardware-troubleshooting-and-bring-up]
---

# Map of content: procedures

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `procedures/` directory. If you do not know which one you need, read [[debugging-method]] first.

## Hardware and bring-up
- [[procedure-new-board-bring-up]]: open this when a board is about to be powered for the first time.
- [[procedure-debug-power-rail]]: open this when a supply is missing, low, noisy or hot.
- [[procedure-measure-with-oscilloscope]]: open this when you need a waveform you can trust.
- [[procedure-recover-unresponsive-board]]: open this when the debugger cannot connect or nothing runs.

## Buses
- [[procedure-debug-uart-no-output]]: open this when the serial console is silent or garbled.
- [[procedure-debug-i2c-bus]]: open this when a device does not acknowledge or the bus is stuck.
- [[procedure-debug-spi-bus]]: open this when reads return all ones, all zeros or shifted bits.
- [[procedure-debug-can-bus]]: open this when frames are lost or a node goes bus-off.
- [[procedure-debug-network-connectivity]]: open this when one machine cannot reach another.

## Crashes and runtime bugs
- [[procedure-debug-hardfault]]: open this when a Cortex-M target lands in a fault handler.
- [[procedure-debug-segfault]]: open this when a host program dies with SIGSEGV.
- [[procedure-debug-stack-overflow]]: open this when corruption depends on call depth or interrupts.
- [[procedure-find-memory-leak]]: open this when memory use only grows.
- [[procedure-find-data-race]]: open this when results differ from run to run.
- [[procedure-debug-timing-jitter]]: open this when a period wobbles or a deadline is missed.

## Build and ship
- [[procedure-debug-linker-errors]]: open this when compilation succeeds but linking fails.
- [[procedure-code-review-checklist]]: open this when a change is waiting for review.
- [[procedure-firmware-release-checklist]]: open this when an image is about to leave your desk.

## Documentation
- [[procedure-read-a-datasheet]]: open this when choosing or wiring a part.
- [[procedure-read-a-reference-manual]]: open this when configuring a peripheral by registers.

## Suggested reading order
1. [[procedure-read-a-datasheet]], then [[procedure-read-a-reference-manual]].
2. [[procedure-measure-with-oscilloscope]], [[procedure-debug-power-rail]], [[procedure-new-board-bring-up]].
3. [[procedure-debug-uart-no-output]], then I2C, SPI and CAN.
4. [[procedure-debug-segfault]], [[procedure-debug-hardfault]], [[procedure-debug-stack-overflow]].
5. Concurrency, timing, linker, recovery, then the two checklists.

## Textbook chapters
`tb-3-09-debugging-tools-and-methodology`, `tb-3-07-linkers-loaders-and-object-files`, `tb-4-09-watchdogs-and-fault-handling`, `tb-4-10-uart`, `tb-4-11-spi`, `tb-4-12-i2c`, `tb-4-13-can-bus`, `tb-4-19-stm32-development`, `tb-5-12-schematics-datasheets-component-selection`, `tb-5-14-test-equipment-oscilloscopes-logic-analyzers`, `tb-5-15-hardware-troubleshooting-and-bring-up`, `tb-6-14-network-troubleshooting`.

## Related reference sheets
[[sheet-gdb-commands]], [[sheet-gcc-flags]], [[sheet-arm-cortex-m-registers]], [[sheet-stm32f446-memory-map-and-peripherals]], [[sheet-serial-protocol-comparison]], [[sheet-electronics-formulas]], [[sheet-linux-commands]], [[sheet-tcp-ip-headers-and-ports]]

## Related snippets and maps
[[snippet-millis-timeout-wraparound]], [[snippet-hex-dump]], [[snippet-pthread-mutex-condvar]], [[moc-debugging]], [[moc-snippets]], [[moc-reference-sheets]], [[moc-embedded]], [[moc-electronics]]
