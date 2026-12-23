---
id: kb-scheduling-algorithms
title: "Scheduling algorithms"
type: note
domain: rtos
tags: [rtos, scheduling]
difficulty: 3
status: draft
prerequisites: [kb-tasks-and-threads]
next: [kb-rate-monotonic-scheduling, kb-starvation-and-fairness]
verified: false
updated: 2026-12-23
aliases: ["RTOS scheduler"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-6-03-scheduling]
---

# Scheduling algorithms

A scheduling algorithm is the rule that picks which ready thread runs next. A preemptive scheduler can take the CPU from a running thread; a cooperative one waits until the thread blocks or yields.

| Algorithm | Rule | Good for | Weakness |
|---|---|---|---|
| Cooperative | run until block or yield | simple sharing, one stack possible | one long step delays everyone |
| Round-robin | equal time slices in turn | fairness among equals | no notion of urgency |
| Fixed-priority preemptive | highest-priority ready thread runs | most RTOSes; analyzable | low priorities can starve |
| Rate-monotonic (RM) | fixed priority, shorter period is higher | periodic tasks | utilization bound below 100 % |
| Earliest deadline first (EDF) | nearest absolute deadline runs | schedules independent tasks up to $U \le 1$ on one core (deadline = period) | harder overload behaviour, less common in small kernels |

FreeRTOS by default (`configUSE_PREEMPTION` 1) uses fixed-priority preemption, with time slicing among ready tasks of equal priority (`configUSE_TIME_SLICING`). A **larger** number is a **higher** task priority. NVIC interrupt priorities on Cortex-M run the other way: smaller number is more urgent.

Fixed-priority preemption, L low and H high priority:

```text
H  ........[run]....[run]....
L  [run run]     [run]    [run]
           ^     ^
           |     H blocks, L resumes
           H becomes ready and preempts at once
```

## Pitfalls

- Giving priority by "importance". For meeting deadlines, urgency (period or deadline) decides; see rate-monotonic scheduling.
- Expecting time slicing to help a lower priority. Slices rotate only among equal priorities.
- Relying on priority order for mutual exclusion ("the high task cannot be interrupted by the low one"). It breaks on time slicing, priority changes, blocking calls inside the section and multicore parts.
- Many distinct priorities with no reason. Each is a timing interaction to analyze.
- Confusing RTOS scheduling with Linux's default policy, which shares CPU time fairly instead of strictly by priority.

## Related

- [[rate-monotonic-scheduling]]
- [[context-switch]]
- [[starvation-and-fairness]]
- [[priority-inversion]]
- [[linux-scheduling]]
- [[nvic]]

Chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-6-03-scheduling`.
