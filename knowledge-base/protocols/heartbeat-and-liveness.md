---
id: kb-heartbeat-and-liveness
title: "Heartbeat and liveness"
type: note
domain: embedded
tags: [heartbeat, liveness, reliability]
difficulty: 2
status: draft
prerequisites: [kb-protocol-state-machines]
next: []
verified: false
updated: 2026-12-23
aliases: [keep-alive, heartbeat]
sources: [tb-4-22-firmware-architecture-patterns, tb-6-17-distributed-systems-fundamentals]
---

# Heartbeat and liveness

A heartbeat is a small periodic message that shows a peer is still alive; liveness detection declares it dead when none arrives within a timeout. It is needed because silence on a link, including an idle [[tcp]] connection, looks the same as a cut cable or a hung device. A timeout can only suspect failure: it cannot distinguish dead from slow.

## Timing

With period $T$, declare loss after $k$ missed intervals plus a margin $m$ for jitter and latency:

$$t_{timeout} = kT + m, \qquad k \ge 2$$

Example: $T = 500$ ms, $k = 3$, $m = 100$ ms gives 1.6 s. Choose it from how fast the system must reach a safe state, then pick $T$. Shorter periods detect sooner but cost bandwidth and power.

## Wrap-safe check

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t last_rx_ms; uint32_t timeout_ms; } liveness;

void liveness_feed(liveness *l, uint32_t now_ms) { l->last_rx_ms = now_ms; }

bool liveness_expired(const liveness *l, uint32_t now_ms)
{
    /* unsigned subtraction stays correct across counter wrap */
    return (uint32_t)(now_ms - l->last_rx_ms) > l->timeout_ms;
}
```

A 32-bit millisecond counter wraps after about 49.7 days.

## What to put in it

A sequence counter (shows losses), uptime or boot count (shows reboots), and a state or health summary. Any valid message may also feed the timer.

## Pitfalls

- Sending the heartbeat from a timer interrupt, which keeps beating while the main application is deadlocked. Send it from the code whose health it reports.
- Comparing `now > last + timeout`, which fails at wrap.
- Feeding the timer on frames that failed the [[crc]] or came from the wrong node.
- A single missed beat causing a drastic action on a noisy link.
- No defined safe action on expiry: a motor controller must stop, not hold the last command.
- Confusing this with a [[watchdog-timers|watchdog]], which resets a processor that stopped servicing it. A system often needs both.

## Related

- [[snippet-millis-timeout-wraparound]]
- [[watchdog-timers]]
- [[fail-fast-vs-fail-safe]]
- [[acknowledgement-and-retry]]
- [[mqtt]]
