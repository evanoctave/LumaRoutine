---
id: kb-rate-monotonic-scheduling
title: "Rate-monotonic scheduling"
type: note
domain: rtos
tags: [rtos, scheduling, analysis]
difficulty: 4
status: draft
prerequisites: [kb-scheduling-algorithms, kb-deadline-and-jitter]
next: [kb-priority-inversion]
verified: false
updated: 2026-12-23
aliases: ["RMS", "RMA", "response-time analysis"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-6-03-scheduling]
---

# Rate-monotonic scheduling

Rate-monotonic (RM) scheduling gives each periodic task a fixed priority by period: shorter period, higher priority. For independent, preemptive tasks on one core with deadline equal to period, no other fixed-priority assignment schedules a task set that RM cannot.

Task $i$ has worst-case execution time $C_i$ and period $T_i$. Utilization and the Liu and Layland sufficient test:

$$U = \sum_{i=1}^{n} \frac{C_i}{T_i} \le n\left(2^{1/n} - 1\right)$$

| n | 1 | 2 | 3 | large |
|---|---|---|---|---|
| bound | 1.000 | 0.828 | 0.780 | $\ln 2 \approx 0.693$ |

$U > 1$ is never schedulable. Between the bound and 1 the test says nothing; use response-time analysis, iterating from $R = C_i$ until it stops changing or exceeds the deadline:

$$R_i = C_i + B_i + \sum_{j \in hp(i)} \left\lceil \frac{R_i}{T_j} \right\rceil C_j$$

$hp(i)$ is the set of higher-priority tasks, $B_i$ the worst blocking by lower-priority tasks (critical sections).

Example, (C, T): (1, 4), (2, 6), (3, 12). $U = 0.833$, above 0.780. Response times are 1, 3 and 10, all within their periods, so it is schedulable.

```c
/* c[], t[] sorted highest priority first; returns -1 on a missed deadline */
long response_time(const long c[], const long t[], int i, long b)
{
    long r = c[i] + b, next;
    for (;;) {
        next = c[i] + b;
        for (int j = 0; j < i; j++) {
            next += (r + t[j] - 1) / t[j] * c[j];
        }
        if (next > t[i]) return -1;
        if (next == r) return r;
        r = next;
    }
}
```

## Pitfalls

- Using average or typical execution times for $C_i$.
- Leaving out ISRs, tick and switching overhead, and blocking.
- Calling a set unschedulable because it fails the utilization bound.
- Applying RM when deadlines are shorter than periods; use deadline-monotonic order (shorter deadline, higher priority).

## Related

- [[scheduling-algorithms]]
- [[deadline-and-jitter]]
- [[priority-inversion]]
- [[real-time-control-loop-design]]
- [[linux-scheduling]]

Chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-6-03-scheduling`.
