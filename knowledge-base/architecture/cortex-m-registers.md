---
id: kb-cortex-m-registers
title: Cortex-M Core Registers
type: note
domain: architecture
tags: [cortex-m, registers]
difficulty: 2
status: draft
prerequisites: [kb-arm-cortex-m-overview]
next: [kb-aapcs-calling-convention, kb-cortex-m-exception-model]
verified: false
updated: 2026-12-23
aliases: [core registers, xPSR, CONTROL register]
sources: [tb-3-02-arm-cortex-m-architecture, tb-3-03-arm-assembly]
---

# Cortex-M Core Registers

Core registers live inside the processor and have no memory address. Instructions name them directly; the debugger shows them with `info registers`. Do not confuse them with peripheral registers, which are memory locations.

| Register | Role |
|---|---|
| R0-R12 | General purpose |
| R13 (SP) | Stack pointer: a banked pair, MSP (Main) and PSP (Process) |
| R14 (LR) | Link register: return address; holds EXC_RETURN inside an exception handler |
| R15 (PC) | Program counter |
| xPSR | Program status: APSR (flags N, Z, C, V, Q), IPSR (active exception number), EPSR (Thumb bit T, IT state) |
| PRIMASK | 1 bit: blocks all exceptions of configurable priority |
| FAULTMASK | 1 bit: also blocks HardFault (not on Armv6-M) |
| BASEPRI | Blocks priority values numerically >= its value; 0 means off (not on Armv6-M) |
| CONTROL | bit 0 nPRIV (Thread mode unprivileged), bit 1 SPSEL (Thread mode uses PSP), bit 2 FPCA (floating-point context active, FPU parts) |

Handler mode always uses MSP. Thread mode uses MSP after reset; an RTOS (Real-Time Operating System) switches tasks to PSP.

Special registers are accessed with `MRS` (read) and `MSR` (write):

```c
/* ARM only */
#include <stdint.h>

static inline uint32_t read_ipsr(void)
{
    uint32_t v;
    __asm__ volatile ("mrs %0, ipsr" : "=r" (v));
    return v;   /* 0 in Thread mode, else the exception number */
}

int in_handler_mode(void) { return read_ipsr() != 0u; }
```

In project code use the CMSIS (Common Microcontroller Software Interface Standard) functions `__get_IPSR()`, `__get_CONTROL()`, `__get_PSP()`, `__set_BASEPRI()`.

## Pitfalls

- Writing CONTROL without a following `ISB` (instruction synchronization barrier).
- Writing an unshifted priority to BASEPRI. STM32F4 implements the top 4 bits of each 8-bit priority, so level 5 is written as `5 << 4`.
- Trying to raise privilege by clearing nPRIV from unprivileged code: the write is ignored. Use `SVC`.
- Reading "SP" in the debugger inside a handler and assuming it is the interrupted task's stack; the task frame may be on PSP.

## Related

[[cortex-m-stack-frames]] · [[aapcs-calling-convention]] · [[privilege-levels]] · [[critical-sections]] · [[context-switch]] · [[sheet-arm-cortex-m-registers]]
