---
id: kb-procedure-read-a-reference-manual
title: "Procedure: read a microcontroller reference manual"
type: procedure
domain: embedded
tags: [procedure, reference-manual, registers, documentation]
difficulty: 3
status: draft
prerequisites: [kb-procedure-read-a-datasheet]
next: []
verified: false
updated: 2026-12-23
aliases: [RM reading]
sources: [tb-4-03-memory-mapped-io-and-registers, tb-4-19-stm32-development]
---

# Procedure: read a microcontroller reference manual

## When to use
You must configure a peripheral at register level, or explain a register value seen in the debugger.

## What you need
The reference manual (STM32F446: RM0390), datasheet DS10693, errata, CMSIS (Cortex Microcontroller Software Interface Standard) device header, debugger. Board on 3.3 V from USB.

## Decision path
```mermaid
flowchart TD
  A["Need a peripheral"] --> B["Read its overview and diagram"]
  B --> C["Clock, reset, pins"]
  C --> D["Functional sequence for your mode"]
  D --> E["Register bits and access types"]
  E --> F{"Registers read back as expected?"}
  F -->|no| G["Clock enable, address, errata"]
  F -->|yes| H["Observe the pin"]
```

## Steps
1. **Do not read it all.** Open the table of contents; read the peripheral's introduction and block diagram.
2. **Find the bus** in the memory map (which AHB or APB bus) and its enable and reset bits in the reset and clock control (RCC) chapter. Note the bus clock frequency ([[clock-trees-and-plls]]).
3. **Pins:** alternate-function number comes from the datasheet table; mode registers are in the GPIO chapter.
4. **Read the functional description** of only your mode. Copy the numbered enable sequence into your notes; order often matters.
5. **Interrupt and DMA sections:** which flag, how it is cleared, which vector and which DMA stream or channel.
6. **Register descriptions:** for each bit record reset value and access: `rw`, `r`, `w`, `rc_w0` (clear by writing 0), `rc_w1` (clear by writing 1). Some flags clear by a read sequence.
7. **Match names with the header** (`stm32f446xx.h`) so your code uses `_Msk` and `_Pos` macros rather than hand-typed numbers.
8. **Predict, then verify:** before running, write the expected hex value; then `x/8wx <base>` in GDB or a peripheral view. Healthy: matches. All zeros usually means the peripheral clock is off.
9. **Check the errata** for the peripheral before blaming your code.

Example of decoding a base address from the header: `GPIOA` is on AHB1; check `GPIOA_BASE` there instead of retyping it.

## Common dead ends
- Copying an initialisation from another STM32 family: register layouts differ.
- Configuring registers before enabling the clock, so writes are silently lost.

## Pitfalls
- `|=` on a multi-bit field without clearing it first.
- Read-modify-write on a write-1-to-clear register clears other pending flags.
- Side effects of debugger reads: viewing a data register can consume a byte and clear a flag.

## Related
[[memory-mapped-io]], [[register-access-patterns]], [[sheet-stm32f446-memory-map-and-peripherals]], [[volatile-keyword]], [[gpio-modes]], [[procedure-read-a-datasheet]]
