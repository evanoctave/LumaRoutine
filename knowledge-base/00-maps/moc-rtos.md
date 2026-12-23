---
id: kb-moc-rtos
title: "Map of content: RTOS and concurrency"
type: moc
domain: rtos
tags: [rtos, concurrency, moc]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [RTOS map, concurrency map]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-2-07-concurrency-and-multithreading]
---

# Map of content: RTOS and concurrency

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `rtos/` directory.

## Foundations

- [[rtos-vs-bare-metal]]: open this when deciding whether a project needs a kernel.
- [[tasks-and-threads]]: open this when creating a task or explaining its states.
- [[freertos-essentials]]: open this when you need the API name or configuration setting.
- [[context-switch]]: open this when asking what is saved on a Cortex-M task switch.

## Scheduling and timing

- [[scheduling-algorithms]]: open this when choosing a policy or assigning priorities.
- [[deadline-and-jitter]]: open this when stating or measuring a timing requirement.
- [[rate-monotonic-scheduling]]: open this when you must show that periodic tasks meet deadlines.
- [[rtos-tick-and-tickless]]: open this when a delay is off by a tick, drifts, or sleep current is high.
- [[software-timers]]: open this when a timeout does not justify its own task.
- [[starvation-and-fairness]]: open this when one task or thread never gets to run.

## Shared state hazards

- [[race-conditions]]: open this when a value is occasionally wrong.
- [[reentrancy]]: open this when a function may be entered twice at once.
- [[deadlock]]: open this when the system hangs with tasks blocked.
- [[priority-inversion]]: open this when a high-priority task is mysteriously late.

## Communication and synchronization

- [[mutex-vs-semaphore]]: open this when choosing a lock or a signal.
- [[queues-and-message-passing]]: open this when data must move between contexts.
- [[task-notifications-and-events]]: open this when waking a task or waiting on several flags.
- [[interrupt-safe-apis]]: open this when an interrupt talks to the kernel.

## Memory

- [[memory-management-in-rtos]]: open this when choosing static or heap allocation.
- [[stack-overflow-detection]]: open this when sizing stacks or chasing an unexplained fault.

## Suggested reading order

1. [[rtos-vs-bare-metal]], [[tasks-and-threads]], [[scheduling-algorithms]], [[context-switch]]
2. [[race-conditions]], [[reentrancy]], [[mutex-vs-semaphore]], [[queues-and-message-passing]]
3. [[freertos-essentials]], [[interrupt-safe-apis]], [[task-notifications-and-events]], [[software-timers]], [[rtos-tick-and-tickless]]
4. [[priority-inversion]], [[deadlock]], [[starvation-and-fairness]]
5. [[memory-management-in-rtos]], [[stack-overflow-detection]]
6. [[deadline-and-jitter]], [[rate-monotonic-scheduling]]

## Textbook chapters

- `tb-4-17-rtos-fundamentals-and-freertos`
- `tb-4-18-zephyr-rtos`
- `tb-4-05-interrupts-and-exceptions`
- `tb-2-07-concurrency-and-multithreading`
- `tb-6-02-processes-and-threads`
- `tb-6-03-scheduling`

## Reference sheets

- [[sheet-arm-cortex-m-registers]]
- [[sheet-stm32f446-memory-map-and-peripherals]]
- [[glossary-rtos-and-concurrency]]

## Procedures

- [[procedure-debug-stack-overflow]]
- [[procedure-find-data-race]]
- [[procedure-debug-timing-jitter]]
- [[procedure-debug-hardfault]]

## Snippets and patterns

- [[snippet-pthread-mutex-condvar]]
- [[snippet-millis-timeout-wraparound]]
- [[snippet-circular-index]]
- [[ring-buffer]]
- [[producer-consumer]]
- [[lock-free-spsc-queue]]
- [[memory-pools]]
