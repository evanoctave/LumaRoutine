---
id: kb-backpressure
title: "Backpressure"
type: note
domain: networking
tags: [networking, distributed-systems, flow-control, queues]
difficulty: 3
status: draft
prerequisites: [kb-message-queues-and-pubsub]
next: []
verified: false
updated: 2026-12-23
aliases: [load shedding, flow control]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Backpressure

Backpressure is the signal or policy by which a slow consumer limits a fast producer. Without it, data piles up in some buffer until memory runs out or latency becomes useless. A buffer absorbs **bursts**; it cannot fix a sustained rate mismatch.

## The arithmetic

With arrival rate $\lambda$ and service rate $\mu$ (items per second), if $\lambda > \mu$ the backlog grows at $\lambda - \mu$, so a buffer with $B$ free slots fills in

$$t_{fill} = \frac{B}{\lambda - \mu}$$

Little's law for a stable system relates the average number in it $L$ to arrival rate and average time spent $W$: $L = \lambda W$.

## The four choices when full

| Policy | Suits | Cost |
|---|---|---|
| Block the producer | Pipelines that can wait | Stall spreads upstream; risk of [[deadlock]] |
| Reject with an error | Servers (HTTP 429 or 503) | Caller must back off |
| Drop newest | Keep the earliest data (first fault record) | Stale view |
| Drop oldest | Live telemetry, latest value matters | Gaps in history |

Mechanisms that already exist: the [[tcp-flow-and-congestion-control|TCP]] receive window, UART hardware [[flow-control]] (RTS/CTS), bounded [[queues-and-message-passing|RTOS queues]].

```c
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>

#define CAP 4u
struct q { int item[CAP]; size_t head, count; unsigned long dropped; };

/* single-threaded; returns false and counts the loss when full */
static bool q_offer(struct q *q, int v)
{
    if (q->count == CAP) { q->dropped++; return false; }
    q->item[(q->head + q->count) % CAP] = v;
    q->count++;
    return true;
}

int main(void)
{
    struct q q = {0};
    for (int i = 0; i < 6; i++)
        (void)q_offer(&q, i);
    assert(q.count == 4 && q.dropped == 2);
    return 0;
}
```

## Pitfalls

- "Fixing" overflow by enlarging the buffer. It only delays failure and adds latency.
- Dropping silently. Count drops and expose the counter.
- Blocking inside an interrupt service routine; an ISR may only drop or signal ([[isr-design-rules]]).
- Non-blocking sockets: ignoring a short count or `EAGAIN` from `send()` loses data or spins. Wait for writability ([[epoll-and-io-multiplexing]]).
- Clients that retry rejected requests immediately, adding load to an overloaded server ([[retry-with-backoff]]).

## Related

[[ring-buffer]] · [[producer-consumer]] · [[message-queues-and-pubsub]] · [[flow-control]] · [[tcp-flow-and-congestion-control]] · [[circuit-breaker-pattern]] · [[moc-networking]]
