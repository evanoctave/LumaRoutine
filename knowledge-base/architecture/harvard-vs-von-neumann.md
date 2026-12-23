---
id: kb-harvard-vs-von-neumann
title: Harvard vs Von Neumann Architecture
type: note
domain: architecture
tags: [architecture, bus]
difficulty: 1
status: draft
prerequisites: []
next: [kb-memory-map-cortex-m]
verified: false
updated: 2026-12-23
aliases: [Harvard architecture, Von Neumann architecture, modified Harvard]
sources: [tb-3-01-computer-organization-and-data-representation, tb-4-01-microcontroller-architecture]
---

# Harvard vs Von Neumann Architecture

A **von Neumann** machine keeps instructions and data in one address space reached over one path. A **Harvard** machine has separate instruction and data memories and paths, so it can fetch an instruction while reading data. Most modern processors are **modified Harvard**: separate paths near the core (buses or L1 caches), one shared address space behind them.

| | Von Neumann | Pure Harvard | Modified Harvard |
|---|---|---|---|
| Address spaces | one | two | usually one |
| Fetch and data access at once | no | yes | yes |
| Code from RAM | natural | not possible | possible |
| Examples | classic stored-program model, Cortex-M0 bus | early DSPs | Cortex-M3/M4/M7, desktop CPUs with split L1 |

DSP means Digital Signal Processor.

**Cortex-M3/M4** have three bus interfaces: I-code and D-code for the code region, and the System bus for SRAM and peripherals, all in one address map.

**AVR** (Arduino Uno's ATmega328P) keeps program flash and data SRAM in separate address spaces. A `const` array in flash is not readable with an ordinary pointer unless the toolchain arranges it:

```text
#include <avr/pgmspace.h>              /* avr-gcc only */
const uint8_t table[] PROGMEM = {1, 2, 3};
uint8_t x = pgm_read_byte(&table[1]);
```

Why it matters:

- On AVR, `const` alone still copies data into scarce RAM.
- On chips with caches, writing code into memory (a bootloader, a just-in-time compiler) needs cache maintenance and barriers before executing it.

## Pitfalls

- Porting AVR flash-access idioms to STM32, where flash is directly readable.
- Reading a `PROGMEM` pointer with `*p`: it reads the RAM address with the same number.
- Executing freshly written code on a cached core without `DSB`, `ISB` and cache maintenance.
- Treating the label as a performance guarantee: bus layout, wait states and DMA contention decide the speed.

## Related

[[memory-map-cortex-m]] · [[cache-basics]] · [[pipelining]] · [[sheet-atmega328p-registers]] · [[bootloaders]]
