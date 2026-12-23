---
id: kb-bootloaders
title: Bootloaders
type: note
domain: embedded
tags: [boot, flash, vector-table]
difficulty: 3
status: draft
prerequisites: [kb-startup-code, kb-linker-scripts]
next: [kb-firmware-update-strategies]
verified: false
updated: 2026-12-23
aliases: [bootloader, DFU]
sources: [tb-4-15-bootloaders]
---

# Bootloaders

A bootloader is a small program that runs first after reset and decides whether to start the application or to update it. It is the one piece of firmware you usually cannot replace in the field, so it should be small, boring and thoroughly tested.

STM32 parts also contain a factory **system memory** bootloader in read-only memory, selected by the BOOT pins; ST application note AN2606 lists the interfaces per device.

## Cortex-M handover

The vector table begins with the initial Main Stack Pointer (MSP) value, then the reset handler address. A custom bootloader on an STM32F446 (flash at `0x08000000`) typically keeps itself in the first sector or sectors and links the application at a later sector boundary.

```
0x08000000  bootloader (own vector table)
0x0800x000  application vector table: [0]=initial MSP, [1]=Reset_Handler
```

Before jumping: verify the image, stop SysTick and peripherals the bootloader used, disable and clear pending interrupts, set the Vector Table Offset Register (`SCB->VTOR`) to the application base, load MSP, and branch to the reset handler. Restoring the reset state by performing a system reset and jumping very early is often simpler than undoing everything.

## Sanity check before jumping

This only rejects obviously absent images (erased flash reads `0xFFFFFFFF`). It is **not** an integrity check.

```c
#include <stdbool.h>
#include <stdint.h>

bool vectors_plausible(uint32_t sp, uint32_t reset,
                       uint32_t ram_start, uint32_t ram_end,
                       uint32_t app_start, uint32_t app_end)
{
    bool sp_ok = sp > ram_start && sp <= ram_end && (sp % 8u) == 0u;
    bool pc_ok = (reset & 1u) != 0u          /* Thumb bit must be set */
              && (reset & ~1u) >= app_start && (reset & ~1u) < app_end;
    return sp_ok && pc_ok;
}
```

## Pitfalls

- Application linker script still starting at the flash base, or `VTOR` not set: the first interrupt runs the bootloader's handler.
- A `VTOR` address not aligned as the architecture requires (to the table size rounded up to a power of two).
- Changing MSP inside a C function that still uses its stack; do the final step in a tiny assembly or CMSIS (Cortex Microcontroller Software Interface Standard) sequence.
- Leaving interrupts enabled or a DMA (direct memory access) transfer running across the jump.
- No way back in: provide a recovery trigger (pin, command, repeated-failure counter) that does not depend on a working application.

## Related

- [[firmware-update-strategies]]
- [[linker-scripts]]
- [[startup-code]]
- [[flash-memory-and-wear]]
- [[secure-boot]]
- [[reset-sources]]
- [[memory-map-cortex-m]]
