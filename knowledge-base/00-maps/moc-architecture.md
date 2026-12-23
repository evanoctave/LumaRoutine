---
id: kb-moc-architecture
title: Computer Architecture Map
type: moc
domain: architecture
tags: [moc, architecture, cortex-m]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [architecture MOC]
sources: [tb-3-01-computer-organization-and-data-representation, tb-3-02-arm-cortex-m-architecture]
---

# Computer Architecture Map

## The Cortex-M core

- [[arm-cortex-m-overview]] - open this when you need to know which core has which feature, or which manual to read.
- [[cortex-m-registers]] - open this when a debugger register dump needs decoding.
- [[memory-map-cortex-m]] - open this when an address needs identifying (flash, SRAM, peripheral, system).
- [[privilege-levels]] - open this when setting up SVC, an MPU or user and kernel separation.

## Code at the instruction level

- [[thumb-instruction-set]] - open this when reading a disassembly.
- [[aapcs-calling-convention]] - open this when mixing assembly and C.
- [[risc-vs-cisc]] - open this when comparing Arm code with x86 code.

## Exceptions, timing and faults

- [[cortex-m-exception-model]] - open this when choosing interrupt priorities or reading a vector table.
- [[cortex-m-stack-frames]] - open this when you need the faulting PC or must size a stack.
- [[interrupt-latency]] - open this when a response deadline is being missed.

## Data access and concurrency

- [[alignment-requirements]] - open this when a pointer cast or packed struct faults.
- [[atomic-operations-and-barriers]] - open this when an interrupt handler or thread shares data.
- [[floating-point-units]] - open this when float code faults or is unexpectedly slow.

## Performance and memory systems

- [[harvard-vs-von-neumann]] - open this when code and data memories behave differently (AVR flash, bootloaders).
- [[pipelining]] - open this when cycle counts do not match instruction counts.
- [[memory-hierarchy]] - open this when deciding where data should live.
- [[cache-basics]] - open this when access order changes run time, or DMA data looks stale.
- [[virtual-memory]] - open this when reasoning about segmentation faults, page faults or `mmap`.
- [[tlb]] - open this when large sparse memory access is slow.

## Suggested reading order

1. [[harvard-vs-von-neumann]], [[risc-vs-cisc]]
2. [[arm-cortex-m-overview]], [[cortex-m-registers]], [[memory-map-cortex-m]]
3. [[thumb-instruction-set]], [[aapcs-calling-convention]]
4. [[cortex-m-exception-model]], [[cortex-m-stack-frames]], [[interrupt-latency]]
5. [[alignment-requirements]], [[atomic-operations-and-barriers]], [[floating-point-units]], [[privilege-levels]]
6. [[pipelining]], [[memory-hierarchy]], [[cache-basics]], [[virtual-memory]], [[tlb]]

## Textbook chapters

- `tb-3-01-computer-organization-and-data-representation`
- `tb-3-02-arm-cortex-m-architecture`
- `tb-3-03-arm-assembly`
- `tb-3-04-risc-v-architecture-and-assembly`
- `tb-3-05-pipelines-caches-and-memory-hierarchy`
- `tb-4-01-microcontroller-architecture`
- `tb-4-05-interrupts-and-exceptions`
- `tb-6-04-virtual-memory`

## Reference sheets

- [[sheet-arm-cortex-m-registers]]
- [[sheet-arm-thumb-instructions]]
- [[sheet-stm32f446-memory-map-and-peripherals]]
- [[sheet-atmega328p-registers]]

## Procedures

- [[procedure-debug-hardfault]]
- [[procedure-debug-stack-overflow]]
- [[procedure-debug-timing-jitter]]
- [[procedure-read-a-reference-manual]]

## Snippets

- [[snippet-bit-set-clear-toggle]]
- [[snippet-read-le-be-integers]]
- [[snippet-endianness-swap]]
- [[snippet-circular-index]]

## Neighbouring maps

[[moc-embedded]] · [[moc-toolchain]] · [[moc-debugging]] · [[HOME]]
