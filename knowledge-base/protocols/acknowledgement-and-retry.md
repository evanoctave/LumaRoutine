---
id: kb-acknowledgement-and-retry
title: "Acknowledgement and retry"
type: note
domain: embedded
tags: [ack, retry, reliability]
difficulty: 3
status: draft
prerequisites: [kb-packet-framing-strategies]
next: [kb-heartbeat-and-liveness]
verified: false
updated: 2026-12-23
aliases: [ACK/NAK, ARQ, stop-and-wait]
sources: [tb-4-10-uart, tb-6-17-distributed-systems-fundamentals]
---

# Acknowledgement and retry

Acknowledgement and retry (automatic repeat request, ARQ) makes delivery reliable over a lossy link: the receiver confirms each message with an acknowledgement (ACK), and the sender retransmits if none arrives in time. The sender can never tell a lost message from a lost ACK, so retransmission creates duplicates and the receiver must detect them with a sequence number.

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Receiver
    S->>R: DATA seq=7
    R--xS: ACK 7 (lost)
    Note over S: timeout
    S->>R: DATA seq=7 (retry)
    Note over R: duplicate, do not apply again
    R->>S: ACK 7
```

## Schemes

| Scheme | In flight | Retransmits |
|---|---|---|
| Stop-and-wait | 1 | that frame |
| Go-back-N | N | the lost frame and all after it |
| Selective repeat | N | only lost frames |

Stop-and-wait is usually enough on a short serial link. Its link utilisation is

$$U = \frac{T_{data}}{T_{data} + T_{turnaround} + T_{ack}}$$

A 64-byte frame at 115200 baud 8N1 (10 bits per byte) takes $T_{data} \approx 5.56$ ms.

## Choosing the timeout and retry policy

- Timeout greater than the worst-case transmit time of the data and the ACK plus the peer's worst processing time (a flash erase can dominate).
- Bound the retry count, then report failure upward.
- On shared networks use exponential backoff with random jitter: wait up to $\min(T_{max}, T_0 \cdot 2^{k})$ before attempt $k+1$.

```c
#include <stdint.h>

uint32_t backoff_ms(unsigned attempt, uint32_t base_ms, uint32_t cap_ms)
{
    uint32_t d = base_ms;
    while (attempt-- > 0 && d < cap_ms) {
        d = d > cap_ms / 2 ? cap_ms : d * 2;
    }
    return d < cap_ms ? d : cap_ms;   /* add jitter at the call site */
}
```

## Pitfalls

- Applying a duplicate "move 10 steps" twice. Deduplicate, or send absolute targets.
- An ACK without a sequence number, so a late one confirms the wrong message.
- Sequence space too small for the window: stop-and-wait needs 1 bit, but either end rebooting needs a resynchronisation rule.
- Acknowledging on reception, before the data is actually stored or accepted.
- Retrying a permanent error such as "unsupported command".
- Layering blind retries at several levels, which multiplies attempts.

## Related

- [[idempotency-and-retries]]
- [[retry-with-backoff]]
- [[protocol-state-machines]]
- [[heartbeat-and-liveness]]
- [[flow-control]]
- [[tcp]]
