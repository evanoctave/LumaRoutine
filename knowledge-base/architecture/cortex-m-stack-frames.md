---
id: kb-cortex-m-stack-frames
title: Cortex-M Exception Stack Frames
type: note
domain: architecture
tags: [cortex-m, stack, hardfault]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-exception-model]
next: [kb-hardfault-debugging]
verified: false
updated: 2026-12-23
aliases: [exception frame, EXC_RETURN, stacked PC]
sources: [tb-4-05-interrupts-and-exceptions, tb-4-09-watchdogs-and-fault-handling]
---

# Cortex-M Exception Stack Frames

On exception entry the Cortex-M hardware pushes the caller-saved registers onto the stack in use at that moment, then loads LR with a magic EXC_RETURN value. Branching to that value unstacks the frame and resumes the interrupted code.

Basic frame, 8 words (32 bytes), SP points at R0 after stacking:

| Offset | 0x00 | 0x04 | 0x08 | 0x0C | 0x10 | 0x14 | 0x18 | 0x1C |
|---|---|---|---|---|---|---|---|---|
| Value | R0 | R1 | R2 | R3 | R12 | LR | PC | xPSR |

With an active FPU context the extended frame adds S0-S15, FPSCR and one reserved word above it: 26 words (104 bytes). Before stacking, the core aligns SP to 8 bytes (`CCR.STKALIGN`), recording any 4-byte padding in bit 9 of the stacked xPSR.

| EXC_RETURN | Returns to | Stack | Frame |
|---|---|---|---|
| 0xFFFFFFF1 | Handler mode | MSP | basic |
| 0xFFFFFFF9 | Thread mode | MSP | basic |
| 0xFFFFFFFD | Thread mode | PSP | basic |
| 0xFFFFFFE1 | Handler mode | MSP | FP extended |
| 0xFFFFFFE9 | Thread mode | MSP | FP extended |
| 0xFFFFFFED | Thread mode | PSP | FP extended |

So bit 2 selects the stack (1 = PSP) and bit 4 the frame type (0 = extended). R4-R11 are not stacked by hardware; they still hold the interrupted code's values at handler entry.

Reading the frame in a fault handler:

```c
/* ARM only */
#include <stdint.h>

struct exc_frame { uint32_t r0, r1, r2, r3, r12, lr, pc, xpsr; };

volatile uint32_t fault_pc, fault_lr;

void fault_report(const struct exc_frame *f)
{
    fault_pc = f->pc;   /* faulting or next instruction */
    fault_lr = f->lr;   /* usually the caller */
    for (;;) { }
}

__attribute__((naked)) void HardFault_Handler(void)
{
    __asm__ volatile (
        "tst lr, #4        \n"
        "ite eq            \n"
        "mrseq r0, msp     \n"
        "mrsne r0, psp     \n"
        "b fault_report    \n");
}
```

## Pitfalls

- Reading MSP from inside an ordinary C handler: its prologue has already moved SP, so offsets are wrong.
- Budgeting 32 bytes per interrupt level when the FPU is in use; each level can cost 104 bytes plus alignment and the handler's own locals.
- With an imprecise BusFault (buffered write), the stacked PC is past the culprit.
- A stack overflow can corrupt or prevent the frame itself; check SP is inside RAM first.

## Related

[[cortex-m-exception-model]] · [[hardfault-debugging]] · [[procedure-debug-hardfault]] · [[stack-usage-analysis]] · [[context-switch]] · [[reading-a-stack-trace]]
