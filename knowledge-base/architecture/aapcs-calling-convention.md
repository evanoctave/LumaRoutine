---
id: kb-aapcs-calling-convention
title: AAPCS Calling Convention
type: note
domain: architecture
tags: [arm, abi, assembly]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-registers]
next: [kb-cortex-m-stack-frames]
verified: false
updated: 2026-12-23
aliases: [AAPCS, ARM calling convention, Procedure Call Standard]
sources: [tb-3-03-arm-assembly]
---

# AAPCS Calling Convention

The AAPCS (Procedure Call Standard for the Arm Architecture) is the contract between a caller and a callee in 32-bit Arm: which registers carry arguments and results, and which must survive a call. Compiler output, hand-written assembly and interrupt hardware all rely on it.

| Register | Use | Must the callee preserve it? |
|---|---|---|
| R0-R3 | Arguments 1-4; R0 (R0:R1 for 64-bit) returns the result | No |
| R4-R11 | Local variables (R9 has a platform-defined role on some systems) | Yes |
| R12 (IP) | Scratch, may be clobbered by linker veneers | No |
| SP | Stack pointer, full-descending | Yes |
| LR | Return address | Save it before making another call |
| S0-S15 | FPU arguments and results (hard-float variant) | No |
| S16-S31 | FPU locals | Yes |

Rules that bite:

- Arguments beyond R3 go on the stack.
- A 64-bit argument starts in an even register: in `f(int a, long long b)`, `a` is in R0 and `b` in R2:R3; R1 is skipped.
- SP must be 8-byte aligned at every public function boundary.
- A struct larger than 4 bytes is returned through memory whose address the caller passes in R0.

```c
#include <stdint.h>

/* a: r0, b: r1, c: r2, d: r3, e: on the stack */
int32_t sum5(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e)
{
    return a + b + c + d + e;
}
```

Disassemble with `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -O2 -S` to see `e` loaded from `[sp]`.

## Pitfalls

- Using R4 in an assembly function without pushing it: the caller fails later, far from the bug.
- Calling C from assembly after pushing an odd number of words; push an even number.
- Calling a function from assembly and then returning with `bx lr` without having saved LR.
- Linking hard-float and soft-float objects: the linker rejects the mix.
- Assuming x86-64 or AArch64 uses these registers; each has its own convention.

## Related

[[cortex-m-registers]] · [[cortex-m-stack-frames]] · [[thumb-instruction-set]] · [[name-mangling-and-extern-c]] · [[sheet-arm-thumb-instructions]]
