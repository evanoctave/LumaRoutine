---
id: kb-arm-cortex-m-overview
title: Arm Cortex-M Overview
type: note
domain: architecture
tags: [cortex-m, mcu, armv7e-m]
difficulty: 2
status: draft
prerequisites: []
next: [kb-cortex-m-registers, kb-memory-map-cortex-m]
verified: false
updated: 2026-12-23
aliases: [Cortex-M]
sources: [tb-3-02-arm-cortex-m-architecture, tb-4-01-microcontroller-architecture]
---

# Arm Cortex-M Overview

Cortex-M is Arm's family of 32-bit processor cores for microcontrollers. Arm designs the core (registers, instruction set, interrupt controller, default memory map); a chip vendor such as STMicroelectronics adds flash, RAM, clocks and peripherals around it. So two documents describe one chip: Arm's (core behaviour) and the vendor's (everything else).

| Core | Architecture | Hardware divide | Exclusive access (LDREX/STREX) | FPU |
|---|---|---|---|---|
| Cortex-M0 / M0+ | Armv6-M | no | no | no |
| Cortex-M3 | Armv7-M | yes | yes | no |
| Cortex-M4 | Armv7E-M (adds DSP instructions) | yes | yes | optional, single precision |
| Cortex-M7 | Armv7E-M | yes | yes | optional, single or double precision |
| Cortex-M33 | Armv8-M Mainline (optional TrustZone) | yes | yes | optional, single precision |

What every Cortex-M shares:

- Executes only Thumb instructions, see [[thumb-instruction-set]].
- The [[nvic|Nested Vectored Interrupt Controller (NVIC)]] is part of the core, and the hardware saves registers on exception entry, so handlers are ordinary C functions.
- A vector table whose word 0 is the initial stack pointer and word 1 is the reset handler address.
- A fixed 4 GiB address map with [[memory-mapped-io|memory-mapped]] peripherals.

The STM32F446RE is a Cortex-M4 with FPU and MPU (Memory Protection Unit), 512 KB flash and 128 KB SRAM (112 KB + 16 KB), up to 180 MHz. Core documents: the *Armv7-M Architecture Reference Manual* and ST PM0214 (Cortex-M4 programming manual). Chip documents: RM0390 (reference manual) and the STM32F446 datasheet.

## Pitfalls

- Searching the ST reference manual for NVIC or SysTick register detail; that is in PM0214.
- Assuming Cortex-M3/M4 code runs on a Cortex-M0: divide becomes a library call, and exclusive-access atomics are unavailable.
- Assuming "Cortex-M4" implies an FPU or an MPU. Both are options the vendor chooses.
- Expecting an MMU (Memory Management Unit). Cortex-M has no [[virtual-memory]]; addresses are physical.

## Related

[[cortex-m-registers]] · [[cortex-m-exception-model]] · [[memory-map-cortex-m]] · [[floating-point-units]] · [[risc-vs-cisc]] · [[sheet-arm-cortex-m-registers]]
