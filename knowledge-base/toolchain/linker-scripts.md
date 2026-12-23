---
id: kb-linker-scripts
title: "Linker scripts"
type: note
domain: toolchain
tags: [toolchain, linker, memory, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-object-files-and-elf]
next: [kb-startup-code]
verified: false
updated: 2026-12-23
aliases: ["ld script", "memory layout file"]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-4-02-bare-metal-programming-and-startup]
---

# Linker scripts

A linker script tells GNU `ld` which memory exists and where each input section goes. Hosted programs use a built-in default; bare-metal firmware needs its own, because only you know the chip's flash and RAM.

Skeleton for an STM32F446RE (512 KiB flash at `0x08000000`, 128 KiB SRAM at `0x20000000`; datasheet DS10693):

```ld
ENTRY(Reset_Handler)
MEMORY {
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
  RAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .isr_vector : { . = ALIGN(4); KEEP(*(.isr_vector)) } > FLASH
  .text : { . = ALIGN(4); *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  .data : { . = ALIGN(4); _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT> FLASH
  _sidata = LOADADDR(.data);
  .bss (NOLOAD) : { . = ALIGN(4); _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
```

| Construct | Meaning |
|---|---|
| `> RAM AT> FLASH` | runs in RAM (VMA), stored in flash (LMA) |
| `.` | location counter |
| `KEEP()` | survive `--gc-sections` even with no references |
| `_sdata = .;` | define a symbol; it is an **address**, not a variable holding one |

In C, declare such symbols as `extern uint32_t _sdata;` and use `&_sdata`.

This skeleton omits what C++ and newlib need (`.init_array`, `.ARM.exidx`, heap symbols). The vendor's script includes them.

## Pitfalls

- Forgetting `KEEP` on the vector table: with `-Wl,--gc-sections` it can be discarded and the chip boots into nothing.
- Reading `_sidata` by value instead of taking its address.
- A new section with no rule becomes an "orphan" placed by heuristics. Link with `-Wl,--orphan-handling=warn`.
- Copying a script from a part with different memory sizes: it links, then faults at run time.
- `_estack` must be 8-byte aligned to satisfy the Arm calling convention.

## Related

- [[sections-text-data-bss]]
- [[startup-code]]
- [[map-files]]
- [[memory-map-cortex-m]]
- [[bootloaders]]
- [[procedure-debug-linker-errors]]
