---
id: kb-floating-point-units
title: Floating-Point Units
type: note
domain: architecture
tags: [fpu, floating-point, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-ieee-754-floating-point]
next: [kb-fixed-point-arithmetic]
verified: false
updated: 2026-12-23
aliases: [FPU, hard float, soft float]
sources: [tb-3-02-arm-cortex-m-architecture, tb-4-24-firmware-optimization]
---

# Floating-Point Units

An FPU (Floating-Point Unit) is hardware that performs IEEE 754 arithmetic. Without one, each floating-point operation is a library call costing many instructions. The Cortex-M4F FPU (FPv4-SP) is **single precision only**: `float` is hardware, `double` is software.

| GCC option | Calls pass values in | FPU instructions |
|---|---|---|
| `-mfloat-abi=soft` | integer registers | none |
| `-mfloat-abi=softfp` | integer registers | yes |
| `-mfloat-abi=hard` | FPU registers | yes |

For STM32F446: `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard`. ABI means Application Binary Interface; all objects and libraries must agree.

Cortex-M4 cycle counts (Arm Cortex-M4 Technical Reference Manual): `VADD`, `VSUB`, `VMUL` 1; `VMLA` 3; `VDIV`, `VSQRT` 14.

The FPU is disabled after reset. Startup code must grant access to coprocessors 10 and 11 in `CPACR` before the first FPU instruction:

```c
/* ARM only */
#include <stdint.h>

#define CPACR (*(volatile uint32_t *)0xE000ED88u)

void fpu_enable(void)
{
    CPACR |= 0xFu << 20;               /* CP10, CP11 full access */
    __asm__ volatile ("dsb\n isb");
}
```

Interrupts and the FPU: by default (`FPCCR.ASPEN` and `LSPEN` set) the hardware reserves space for S0-S15 and FPSCR in the exception frame and saves them only if the handler uses the FPU ("lazy stacking").

## Pitfalls

- A UsageFault (`NOCP`) at the first float operation: the FPU was never enabled.
- `x * 0.5` with `float x` promotes to `double` and calls software routines. Write `0.5f`; use `-Wdouble-promotion`.
- `sin()` instead of `sinf()`.
- An RTOS port that does not save S16-S31 on context switch.

## Related

[[ieee-754-floating-point]] · [[fixed-point-arithmetic]] · [[cortex-m-stack-frames]] · [[startup-code]] · [[aapcs-calling-convention]]
