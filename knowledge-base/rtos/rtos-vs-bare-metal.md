---
id: kb-rtos-vs-bare-metal
title: "RTOS vs bare metal"
type: note
domain: rtos
tags: [rtos, architecture]
difficulty: 2
status: draft
prerequisites: [kb-superloop-architecture]
next: [kb-tasks-and-threads]
verified: false
updated: 2026-12-23
aliases: ["bare metal or RTOS"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# RTOS vs bare metal

A real-time operating system (RTOS) is a small library that adds a priority-based scheduler, blocking calls and inter-task communication to firmware. "Bare metal" means no scheduler: a `main()` loop plus interrupt service routines (ISRs). "Real-time" means a response is correct only if it arrives before its deadline; it does not mean fast.

| Question | Superloop (bare metal) | Preemptive RTOS |
|---|---|---|
| Worst-case latency of main-level work | about one full loop pass plus ISR time | interrupt and switch time plus higher-priority work and blocking |
| Waiting for an event | flag polling or hand-written state machine | task blocks; the CPU runs something else |
| RAM | one stack | one stack and one control block per task |
| Typical bugs | a slow step delays everything | races, deadlock, priority inversion, stack overflow |

Reasonable reasons to add an RTOS:

- Several activities with different deadlines, at least one of them long-running (a flash erase beside a control loop).
- A vendor network or wireless stack expects one (ESP-IDF is built on FreeRTOS).
- Blocking code would replace a tangle of state machines.

Reasons to stay bare metal: a few short periodic jobs, very little RAM, a need to argue timing by inspection, or an ultra-low-power design that is asleep between interrupts.

A middle ground is a cooperative or event-driven design: handlers run to completion from a queue, on one stack, so handlers never preempt each other.

## Pitfalls

- Adding an RTOS to "make it faster". Context switches and kernel calls only add CPU cost; the gain is bounded latency for urgent work.
- One task per peripheral by reflex. Each costs a stack and adds shared-state hazards. Create a task when something needs its own priority or blocks independently.
- Assuming the RTOS makes the system real-time. Priorities, blocking and execution times still have to be analyzed.
- Forgetting that a hard deadline of a few microseconds belongs in hardware or an ISR under either design.

## Related

- [[superloop-architecture]]
- [[event-driven-firmware]]
- [[tasks-and-threads]]
- [[scheduling-algorithms]]
- [[deadline-and-jitter]]
- [[interrupts-vs-polling]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
