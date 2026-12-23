---
id: kb-flash-memory-and-wear
title: Flash Memory and Wear
type: note
domain: embedded
tags: [flash, endurance, storage]
difficulty: 3
status: draft
prerequisites: []
next: [kb-nonvolatile-storage]
verified: false
updated: 2026-12-23
aliases: [flash wear, endurance]
sources: [tb-4-15-bootloaders, tb-4-01-microcontroller-architecture]
---

# Flash Memory and Wear

Flash is nonvolatile memory in which programming can only change bits from 1 to 0, and only erasing a whole block (sector or page) sets them back to 1. Each erase cycle wears the cells, so a block survives a limited number of erases.

## STM32F446RE main flash (512 KB, reference manual RM0390)

| Sectors | Size each | Start of first |
|---|---|---|
| 0 to 3 | 16 KB | `0x08000000` |
| 4 | 64 KB | `0x08010000` |
| 5 to 7 | 128 KB | `0x08020000` |

Datasheet DS10693 specifies an endurance of 10 000 erase cycles minimum; data retention depends on cycle count and temperature.

## Lifetime estimate

If a record of $r$ bytes is appended into a region of $k$ sectors of $S$ bytes, erasing only when full:

$$\text{total updates} \approx \frac{S}{r}\cdot k \cdot E$$

With $S=16384$, $r=16$, $k=2$, $E=10^4$: $1024 \times 2 \times 10^4 = 2.048\times10^7$ updates, about 233 days at one update per second. Erasing for every update instead gives only $E = 10^4$ updates per sector, under 3 hours at that rate.

## Rules

- Erase before rewriting; spread erases across blocks (**wear levelling**).
- Program with the width allowed by the supply voltage (the `PSIZE` field).
- The F446 has a single flash bank: instruction fetches from flash stall while it is being erased or programmed. A large-sector erase takes on the order of a second, so interrupt handlers in flash are delayed too.

## Pitfalls

- Logging or saving a counter to the same sector on every loop iteration.
- Erasing the sector that holds running code, or the vector table.
- Losing power mid-erase or mid-program: contents are undefined, possibly reading correctly once and wrongly later. Validate with a CRC (cyclic redundancy check) and keep a previous copy.
- Treating flash like RAM through a plain pointer write; it needs the unlock and program sequence.
- Forgetting cache: after erase or program, the flash data and instruction caches may hold old values; reset them as RM0390 describes.
- Confusing this internal NOR flash with NAND, which also needs bad-block management and error-correcting codes.

## Related

- [[nonvolatile-storage]]
- [[bootloaders]]
- [[firmware-update-strategies]]
- [[brown-out-detection]]
- [[crc]]
- [[memory-map-cortex-m]]
