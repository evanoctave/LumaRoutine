---
id: kb-clock-skew-and-logical-clocks
title: "Clock skew and logical clocks"
type: note
domain: networking
tags: [networking, distributed-systems, time, ordering]
difficulty: 4
status: draft
prerequisites: [kb-time-synchronization]
next: [kb-consensus-basics]
verified: false
updated: 2026-12-23
aliases: [Lamport clock, vector clock, clock drift]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Clock skew and logical clocks

**Clock skew** is the difference between two clocks at one instant; **drift** is the rate at which a clock gains or loses. Because skew is never zero, wall-clock timestamps from different machines cannot reliably say which event happened first. **Logical clocks** order events by cause and effect instead of by time.

## Drift magnitude

An oscillator error of 20 parts per million (ppm) is $86400 \times 20 \times 10^{-6} = 1.728$ s per day. Two such clocks erring in opposite directions separate twice as fast. Take the real tolerance from the crystal's datasheet ([[crystal-oscillators]]).

## Happened-before

Leslie Lamport (1978): $a \to b$ if $a$ precedes $b$ in the same process, or $a$ is a send and $b$ its receive, or by a chain of these. Events related in neither direction are **concurrent**.

## Lamport clock

Increment before each local event or send; send the value along; on receive take the maximum, then add one.

```c
#include <assert.h>
#include <stdint.h>

static uint64_t lc_tick(uint64_t *c) { return ++*c; }   /* local event or send */

static uint64_t lc_recv(uint64_t *c, uint64_t msg)
{
    if (msg > *c)
        *c = msg;
    return ++*c;
}

int main(void)
{
    uint64_t a = 0, b = 0;
    uint64_t sent = lc_tick(&a);
    assert(lc_recv(&b, sent) > sent);
    return 0;
}
```

Guarantee: $a \to b$ implies $L(a) < L(b)$. The converse is false. Ties broken by node ID give a total order.

## Vector clock

Each node keeps one counter per node; on receive take the element-wise maximum and increment its own entry. $V(a) \le V(b)$ in every element, with $V(a) \ne V(b)$, holds exactly when $a \to b$; otherwise, for distinct events, they are concurrent and a conflict must be resolved. Cost: size grows with the number of nodes.

| Need | Use |
|---|---|
| Measure a duration on one machine | Monotonic clock |
| Show a human when something happened | Synchronized UTC |
| Order causally related messages | Lamport clock or sequence numbers |
| Detect concurrent updates | Vector clock |

## Pitfalls

- Last-write-wins by timestamp: the node with the fast clock always wins.
- Subtracting wall-clock times for a timeout; a clock step makes it negative or huge.
- Comparing millisecond tick counts from two boards that started at different times.
- Logical counters that reset on reboot; persist them or add a boot number.

## Related

[[time-synchronization]] · [[consensus-basics]] · [[cap-theorem]] · [[distributed-systems-fallacies]] · [[snippet-millis-timeout-wraparound]] · [[cpp-atomics-and-memory-order]] · [[moc-networking]]
