---
id: kb-context-switch
title: "Context switch"
type: note
domain: rtos
tags: [rtos, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-tasks-and-threads, kb-cortex-m-stack-frames]
next: [kb-interrupt-latency]
verified: false
updated: 2026-12-23
aliases: ["task switch", "PendSV"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-4-05-interrupts-and-exceptions]
---

# Context switch

A context switch saves the CPU state of the running thread and restores that of another, so each resumes as if never interrupted. In an RTOS the "context" is the registers and the stack pointer; a switch between Linux processes also changes the address space.

On Cortex-M the FreeRTOS port does the switch in the PendSV exception, set to the lowest priority so it runs only after all other active interrupts finish. Threads use the process stack pointer (PSP); handlers use the main stack pointer (MSP).

| Step | Done by | Saved or restored |
|---|---|---|
| Exception entry | hardware | r0-r3, r12, LR, PC, xPSR onto the task stack |
| PendSV handler | software | r4-r11 (the Cortex-M4F port also saves the EXC_RETURN value) |
| Floating-point unit (FPU) in use | hardware and software | s0-s15 and FPSCR (hardware, possibly lazily), s16-s31 (software) |
| Swap | software | store PSP in old TCB (task control block), pick next task, load its PSP |
| Exception return | hardware | pops the basic frame, resumes the new task |

A switch is requested by setting the PendSV pending bit, from a kernel call that blocks or wakes a higher-priority task, or from the tick interrupt. An ISR requests it with `portYIELD_FROM_ISR(woken)`.

The cost is the instructions above plus the scheduler's selection code, flash wait states and FPU state. It depends on clock, compiler and configuration, so measure it: toggle a GPIO in two tasks, or read the DWT (Data Watchpoint and Trace) cycle counter.

## Pitfalls

- Omitting `portYIELD_FROM_ISR` after a `...FromISR` call woke a higher-priority task: it runs only at the next scheduling point, often up to one tick later.
- Sizing stacks without room for the exception frame and, on Cortex-M4F, the much larger floating-point frame.
- Raising PendSV priority: a switch could then interrupt another handler.
- Quoting a cycle count from another port or compiler as if it were yours.

## Related

- [[cortex-m-stack-frames]]
- [[cortex-m-exception-model]]
- [[cortex-m-registers]]
- [[aapcs-calling-convention]]
- [[floating-point-units]]
- [[interrupt-latency]]
- [[interrupt-safe-apis]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
