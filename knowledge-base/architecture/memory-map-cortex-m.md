---
id: kb-memory-map-cortex-m
title: Cortex-M Memory Map
type: note
domain: architecture
tags: [cortex-m, memory-map, bit-band]
difficulty: 2
status: draft
prerequisites: [kb-arm-cortex-m-overview]
next: [kb-memory-mapped-io]
verified: false
updated: 2026-12-23
aliases: [address map, bit-banding]
sources: [tb-3-02-arm-cortex-m-architecture, tb-4-03-memory-mapped-io-and-registers]
---

# Cortex-M Memory Map

Cortex-M has one 4 GiB physical address space, divided by the architecture into fixed regions. Code, RAM and peripheral registers are all reached with ordinary loads and stores.

| Range | Region | STM32F446 use |
|---|---|---|
| 0x00000000-0x1FFFFFFF | Code | Boot alias at 0x0; flash at 0x08000000 |
| 0x20000000-0x3FFFFFFF | SRAM | SRAM1 0x20000000 (112 KB), SRAM2 0x2001C000 (16 KB) |
| 0x40000000-0x5FFFFFFF | Peripheral | APB and AHB peripherals |
| 0x60000000-0x9FFFFFFF | External RAM | FMC and QUADSPI external memory |
| 0xA0000000-0xDFFFFFFF | External device | FMC control registers at 0xA0000000 |
| 0xE0000000-0xFFFFFFFF | System | Private Peripheral Bus: SysTick, NVIC, SCB, DWT |

Each region has default attributes: **Normal** memory (code, SRAM) may be buffered, cached and accessed speculatively; **Device** memory (peripherals) keeps access order and size; the Private Peripheral Bus is strongly ordered, and the whole system region is execute-never.

**Bit-banding** (optional on Cortex-M3/M4, present on STM32F4) maps each bit of the first 1 MB of SRAM and of peripheral space to a whole word, so one store changes one bit atomically:

$$\text{alias} = \text{alias base} + 32 \times \text{byte offset} + 4 \times \text{bit}$$

Alias bases: 0x22000000 (SRAM), 0x42000000 (peripheral).

```c
#include <stdint.h>

/* addr must lie in the first 1 MB of SRAM or peripheral space. */
static inline uint32_t bitband_alias(uint32_t addr, unsigned bit)
{
    uint32_t base = addr & 0xF0000000u;
    return base + 0x02000000u + (addr - base) * 32u + bit * 4u;
}

/* bit 3 of 0x20000004 */
uint32_t example(void) { return bitband_alias(0x20000004u, 3); } /* 0x2200008C */
```

## Pitfalls

- Using bit-band addresses on a Cortex-M0 or M7, which do not have it.
- Bit-banding a status register whose flags clear on write: the hardware still does a read-modify-write of the whole register.
- Running STM32F405 code on the F446: the F405 has 64 KB CCM (core-coupled memory) RAM at 0x10000000; the F446 has none.
- Dereferencing a null pointer and expecting a fault: address 0 is readable memory on STM32.

## Related

[[memory-mapped-io]] · [[linker-scripts]] · [[sheet-stm32f446-memory-map-and-peripherals]] · [[register-access-patterns]] · [[harvard-vs-von-neumann]]
