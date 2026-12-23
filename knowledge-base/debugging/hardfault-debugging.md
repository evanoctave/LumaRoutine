---
id: kb-hardfault-debugging
title: "HardFault debugging"
type: note
domain: debugging
tags: [debugging, hardfault, cortex-m, cfsr]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-exception-model, kb-cortex-m-stack-frames]
next: [kb-memory-corruption-symptoms]
verified: false
updated: 2026-12-23
aliases: [HardFault, fault handler]
sources: [tb-4-09-watchdogs-and-fault-handling, tb-3-02-arm-cortex-m-architecture]
---

# HardFault debugging

A **HardFault** is the Cortex-M exception taken when the processor cannot do what an instruction asked and no more specific fault handler takes it. MemManage, BusFault and UsageFault are disabled after reset, so their causes escalate to HardFault until you enable them in `SCB->SHCSR`. On entry the hardware pushes `r0-r3, r12, lr, pc, xPSR` onto the active stack: the stacked `pc` is your main clue.

## Registers (Cortex-M3/M4 System Control Block)

| Register | Address | Read it for |
|---|---|---|
| CFSR | `0xE000ED28` | Cause (table below) |
| HFSR | `0xE000ED2C` | bit 30 FORCED: escalated; bit 1 VECTTBL |
| MMFAR | `0xE000ED34` | Data address, if CFSR bit 7 (MMARVALID) |
| BFAR | `0xE000ED38` | Data address, if CFSR bit 15 (BFARVALID) |

| CFSR bit | Name | Typical cause |
|---|---|---|
| 0 / 1 | IACCVIOL / DACCVIOL | Memory protection or execute-never violation |
| 4 / 12 | MSTKERR / STKERR | Exception stacking failed: suspect stack overflow |
| 9 | PRECISERR | Bad address; stacked pc is the culprit |
| 10 | IMPRECISERR | Buffered write failed; stacked pc is later than the culprit |
| 16 | UNDEFINSTR | Executing data or garbage |
| 17 | INVSTATE | Branch to an address with bit 0 clear (bad function pointer) |
| 19 | NOCP | Floating-point instruction with the unit disabled |
| 24 / 25 | UNALIGNED / DIVBYZERO | Unaligned access; divide by zero (trap must be enabled in `CCR`) |

## Capture handler

```c
#include <stdint.h>

volatile uint32_t g_frame[8], g_cfsr, g_hfsr;

__attribute__((used)) static void fault_report(const uint32_t *sp)
{
    for (int i = 0; i < 8; i++) g_frame[i] = sp[i];  /* [5]=lr [6]=pc */
    g_cfsr = *(volatile uint32_t *)0xE000ED28u;
    g_hfsr = *(volatile uint32_t *)0xE000ED2Cu;
    for (;;) { }
}

__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile(
        "tst lr, #4       \n"  /* EXC_RETURN bit 2: MSP or PSP */
        "ite eq           \n"
        "mrseq r0, msp    \n"
        "mrsne r0, psp    \n"
        "b fault_report   \n");
}
```

Then `addr2line -e firmware.elf` on `g_frame[6]` ([[reading-a-stack-trace]]). Executing `udf #0` in QEMU `netduinoplus2` gives `CFSR = 0x00010000`, `HFSR = 0x40000000`.

## Pitfalls

- A C handler without `naked` moves the stack pointer before you read it.
- Trusting BFAR or MMFAR without the valid bit.
- If the stack itself overflowed, the handler may fault again (lockup).
- Expecting a null read to fault: on STM32F4, address 0 aliases boot memory.
- IMPRECISERR: while debugging only, set `DISDEFWBUF` in `SCnSCB->ACTLR` to make writes precise.

## Related

- [[procedure-debug-hardfault]]
- [[cortex-m-exception-model]]
- [[cortex-m-stack-frames]]
- [[stack-overflow-detection]]
- [[sheet-arm-cortex-m-registers]]
