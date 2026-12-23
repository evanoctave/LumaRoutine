---
id: kb-idempotency-and-retries
title: "Idempotency and retries"
type: note
domain: networking
tags: [networking, distributed-systems, reliability]
difficulty: 3
status: draft
prerequisites: [kb-distributed-systems-fallacies]
next: [kb-message-queues-and-pubsub]
verified: false
updated: 2026-12-23
aliases: [idempotent operations, deduplication]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Idempotency and retries

An operation is **idempotent** if doing it several times has the same effect as doing it once. It matters because after a timeout the sender cannot know whether the work happened, so the only way to make progress is to retry, and the retry must not repeat the effect.

| Idempotent | Not idempotent |
|---|---|
| set relay to ON | toggle relay |
| set target position to 90 degrees | move by 10 degrees |
| delete record 42 | append a reading |
| write block 7 of a firmware image | append the next block |

## Making anything idempotent: request IDs

The sender chooses an ID per logical request and reuses it on every retry. The receiver remembers recent IDs and, for a repeat, returns the stored result without doing the work again.

```c
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SEEN 8u
struct dedup { uint32_t id[SEEN]; size_t next, used; };

/* true the first time an id is seen (within the last SEEN ids) */
static bool first_time(struct dedup *d, uint32_t id)
{
    for (size_t i = 0; i < d->used; i++)
        if (d->id[i] == id)
            return false;
    d->id[d->next] = id;
    d->next = (d->next + 1u) % SEEN;
    if (d->used < SEEN)
        d->used++;
    return true;
}

int main(void)
{
    struct dedup d = {0};
    assert(first_time(&d, 7));
    assert(!first_time(&d, 7));
    return 0;
}
```

The window is finite: it must be longer than the longest possible retry delay. If a duplicate must be rejected after a reboot, the IDs (or a last sequence number) must be stored in [[nonvolatile-storage]].

## Retry rules

1. Set a timeout on every attempt and a limit on total attempts or total time.
2. Retry only errors that may pass (timeout, 503), not ones that will repeat (400, 401).
3. Back off exponentially with random jitter so that clients do not return in step ([[retry-with-backoff]]).
4. Retry at one layer. Three layers with 3 attempts each can turn one request into 27.
5. Stop calling a dependency that keeps failing ([[circuit-breaker-pattern]]).

## Pitfalls

- Generating a new ID for each retry, which defeats deduplication.
- IDs that restart at 1 after a reboot, so new requests look like duplicates.
- Recording the ID and performing the effect as two separate steps: a crash between them either loses or repeats the work. Commit them atomically where possible.
- Believing [[tcp|TCP]] removes duplicates for you. It does within one connection, not across reconnects.

## Related

[[retry-with-backoff]] · [[acknowledgement-and-retry]] · [[http-basics]] · [[mqtt]] · [[message-queues-and-pubsub]] · [[distributed-systems-fallacies]] · [[moc-networking]]
