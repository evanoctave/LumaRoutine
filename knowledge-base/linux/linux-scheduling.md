---
id: kb-linux-scheduling
title: "Linux scheduling"
type: note
domain: linux
tags: [linux, scheduler, real-time, priority]
difficulty: 3
status: draft
prerequisites: [kb-processes-and-threads]
next: [kb-cgroups-and-namespaces]
verified: false
updated: 2026-12-23
aliases: [SCHED_FIFO, nice, EEVDF, CFS]
sources: [tb-6-03-scheduling]
---

# Linux scheduling

The Linux scheduler decides which runnable thread runs on each CPU. Scheduling attributes are per thread. Real-time policies always preempt normal ones.

| Policy | Priority knob | Behaviour |
|---|---|---|
| `SCHED_DEADLINE` | runtime, deadline, period | earliest deadline first with a reserved budget; ranks above the others |
| `SCHED_FIFO` | static 1-99 | runs until it blocks, yields or a higher priority preempts |
| `SCHED_RR` | static 1-99 | like FIFO, with a time slice among equal priorities |
| `SCHED_OTHER` (normal) | nice -20 to 19 | fair sharing; lower nice gets more CPU |
| `SCHED_BATCH`, `SCHED_IDLE` | nice / none | throughput work / only when otherwise idle |

The normal class was implemented by the Completely Fair Scheduler (CFS); since kernel 6.6 it picks tasks with the EEVDF (earliest eligible virtual deadline first) algorithm. In both, nice sets a **weight**. `sched(7)` gives a factor of about 1.25 per nice step, so for two busy threads on one CPU differing by $d$ steps:

$$\text{share of the favoured thread} \approx \frac{1.25^{d}}{1.25^{d} + 1}$$

For $d = 5$ this is about 75 %.

```bash
nice -n 10 make -j8                 # lower priority for a build
renice -n 5 -p 1234                 # change a running process
chrt -p 1234                        # show policy and priority
sudo chrt -f 50 ./control_loop      # SCHED_FIFO priority 50
taskset -c 2 ./control_loop         # pin to CPU 2
```

Real-time priorities need privilege (`CAP_SYS_NICE`) or a suitable `RLIMIT_RTPRIO`. By default real-time tasks are limited to 950000 us of every 1000000 us (`/proc/sys/kernel/sched_rt_runtime_us`), so a runaway loop cannot lock the machine completely; check the value on the target.

A real-time policy gives priority, not guaranteed latency. For bounded latency you also need a suitable kernel (the `PREEMPT_RT` option, mainline since 6.12), locked memory (`mlockall`), no page faults in the loop, and measurement under load (for example with `cyclictest`).

## Pitfalls

- A `SCHED_FIFO` thread that busy-waits, starving everything below it on that CPU.
- Expecting `nice` to matter when the CPU is not contended.
- Expecting nice to work across control groups: CPU share is divided between groups first.
- Sharing a mutex between priorities without priority inheritance (`PTHREAD_PRIO_INHERIT`).
- Sleeping a relative interval in a periodic loop, which drifts; use `clock_nanosleep` with `TIMER_ABSTIME`.

## Related

- [[scheduling-algorithms]]
- [[priority-inversion]]
- [[cgroups-and-namespaces]]
- [[deadline-and-jitter]]
- [[rate-monotonic-scheduling]]
- [[real-time-control-loop-design]]
