---
id: kb-moc-debugging
title: "Map of content: debugging"
type: moc
domain: debugging
tags: [debugging, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [debugging map]
sources: [tb-3-09-debugging-tools-and-methodology, tb-4-09-watchdogs-and-fault-handling]
---

# Map of content: debugging

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `debugging/` directory.

## Method and process

- [[debugging-method]]: open this when you are stuck or about to change code at random.
- [[minimal-reproducible-examples]]: open this when you need to shrink a failure or ask for help.
- [[bisecting-regressions]]: open this when it used to work.
- [[heisenbugs]]: open this when observing the bug makes it vanish.
- [[post-mortem-writing]]: open this when the bug is fixed and was expensive.

## Seeing what a program did

- [[reading-a-stack-trace]]: open this when you have a backtrace or a bare address.
- [[core-dumps]]: open this when a Linux process crashed and you were not watching.
- [[printf-debugging-and-logging]]: open this when you need history without halting.
- [[gdb-watchpoints-and-breakpoints]]: open this when you must stop at a place or catch who writes a variable.

## Embedded and remote targets

- [[swd-and-jtag]]: open this when you are wiring or choosing a debug interface.
- [[openocd-and-debug-probes]]: open this when the probe will not connect or flash.
- [[remote-debugging-with-gdb]]: open this when the program runs on a board, server or QEMU.
- [[hardfault-debugging]]: open this when a Cortex-M lands in a fault handler.

## Memory, concurrency and analysis tools

- [[memory-corruption-symptoms]]: open this when behaviour contradicts the source.
- [[address-sanitizer-output]]: open this when you are reading an ASan report.
- [[valgrind-memcheck]]: open this when you suspect leaks or uninitialized data and cannot rebuild.
- [[thread-sanitizer-output]]: open this when threads give inconsistent results.
- [[static-analysis-tools]]: open this when you want defects found before running anything.

## Suggested reading order

1. [[debugging-method]], [[minimal-reproducible-examples]]
2. [[reading-a-stack-trace]], [[gdb-watchpoints-and-breakpoints]], [[core-dumps]]
3. [[memory-corruption-symptoms]], [[address-sanitizer-output]], [[valgrind-memcheck]], [[thread-sanitizer-output]], [[static-analysis-tools]]
4. [[printf-debugging-and-logging]], [[heisenbugs]], [[bisecting-regressions]]
5. [[swd-and-jtag]], [[openocd-and-debug-probes]], [[remote-debugging-with-gdb]], [[hardfault-debugging]]
6. [[post-mortem-writing]]

## Textbook chapters

- `tb-3-09-debugging-tools-and-methodology`
- `tb-4-09-watchdogs-and-fault-handling`
- `tb-4-19-stm32-development`
- `tb-4-23-firmware-testing`
- `tb-5-14-test-equipment-oscilloscopes-logic-analyzers`
- `tb-5-15-hardware-troubleshooting-and-bring-up`

## Procedures

- [[procedure-debug-segfault]]
- [[procedure-find-memory-leak]]
- [[procedure-find-data-race]]
- [[procedure-debug-hardfault]]
- [[procedure-debug-stack-overflow]]
- [[procedure-debug-linker-errors]]
- [[procedure-debug-uart-no-output]]
- [[procedure-debug-i2c-bus]]
- [[procedure-debug-spi-bus]]
- [[procedure-debug-can-bus]]
- [[procedure-debug-network-connectivity]]
- [[procedure-debug-power-rail]]
- [[procedure-debug-timing-jitter]]
- [[procedure-new-board-bring-up]]
- [[procedure-recover-unresponsive-board]]

## Reference sheets

- [[sheet-gdb-commands]]
- [[sheet-gcc-flags]]
- [[sheet-arm-cortex-m-registers]]
- [[sheet-git-commands]]

## Snippets

- [[snippet-hex-dump]]
- [[snippet-static-assert]]
- [[snippet-millis-timeout-wraparound]]
- [[snippet-posix-signal-handler]]

## Neighbouring maps

- [[moc-toolchain]]
- [[moc-embedded]]
- [[moc-electronics]]
- [[moc-linux]]
