---
id: kb-kernel-synchronization
title: "Kernel synchronization"
type: note
domain: linux
tags: [linux, kernel, concurrency]
difficulty: 4
status: draft
prerequisites: [kb-race-conditions, kb-kernel-modules]
next: [kb-interrupt-handling-in-linux]
verified: false
updated: 2026-12-23
aliases: ["spinlock", "RCU"]
sources: [tb-6-07-kernel-modules, tb-6-08-device-drivers]
---

# Kernel synchronization

Kernel code runs concurrently on several CPUs and can be preempted or interrupted, so shared data needs protection. The first question for choosing a primitive is: **may this context sleep?** Interrupt handlers, softirqs and code holding a spinlock may not.

| Primitive | Waiting behaviour | Use for |
|---|---|---|
| `spinlock_t` | busy-waits | very short sections; data shared with interrupt context |
| `struct mutex` | sleeps | longer sections in process context only |
| `atomic_t`, `refcount_t` | lock-free operations | single counters; reference counts |
| `struct completion`, wait queue | sleeps until signalled | "wait until the hardware is done" |
| RCU (read-copy-update) | readers never block; updaters publish a copy and wait before freeing | read-mostly pointer structures |

| Data also touched from | Lock call in process context |
|---|---|
| process context only | `mutex_lock` or `spin_lock` |
| softirq or timer | `spin_lock_bh` |
| hard interrupt handler | `spin_lock_irqsave` |

```c
#include <linux/mutex.h>
#include <linux/spinlock.h>

static DEFINE_SPINLOCK(stats_lock);
static unsigned long stats_events, stats_bytes;

/* The pair must change together, so two atomics would not be enough. */
void stats_add(unsigned long len)
{
	unsigned long flags;

	spin_lock_irqsave(&stats_lock, flags);
	stats_events++;
	stats_bytes += len;
	spin_unlock_irqrestore(&stats_lock, flags);
}

static DEFINE_MUTEX(cfg_lock);
static int cfg_value;

int cfg_set(int v)
{
	if (mutex_lock_interruptible(&cfg_lock))
		return -ERESTARTSYS;	/* a signal arrived */
	cfg_value = v;
	mutex_unlock(&cfg_lock);
	return 0;
}
```

Enable lock debugging on a development kernel: `CONFIG_PROVE_LOCKING` (lockdep) reports dangerous lock orders even when no deadlock has happened, and `CONFIG_DEBUG_ATOMIC_SLEEP` catches sleeping in atomic context.

## Pitfalls

- `copy_to_user`, `kmalloc(GFP_KERNEL)` or `msleep` under a spinlock. All can sleep.
- Plain `spin_lock` for data that an interrupt handler on the same CPU also takes: deadlock.
- Two paths taking two locks in opposite orders.
- Believing `volatile` synchronises anything.
- Testing only on one CPU, where many races never show.

## Related

[[race-conditions]] · [[deadlock]] · [[mutex-vs-semaphore]] · [[atomic-operations-and-barriers]] · [[interrupt-handling-in-linux]] · [[volatile-keyword]] · [[critical-sections]]
