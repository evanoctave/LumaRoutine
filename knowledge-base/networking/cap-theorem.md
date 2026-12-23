---
id: kb-cap-theorem
title: "CAP theorem"
type: note
domain: networking
tags: [networking, distributed-systems, consistency]
difficulty: 3
status: draft
prerequisites: [kb-distributed-systems-fallacies]
next: [kb-consensus-basics]
verified: false
updated: 2026-12-23
aliases: [CAP, Brewer's theorem]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# CAP theorem

The CAP theorem says that a replicated data system cannot guarantee both consistency and availability while the network between replicas is partitioned. Eric Brewer conjectured it in 2000; Seth Gilbert and Nancy Lynch proved a formal version in 2002. The practical question it asks is: **when replicas cannot talk, do we refuse some requests, or answer with data that may be stale or conflicting?**

## Precise meanings

| Letter | Meaning in the theorem |
|---|---|
| C, consistency | Linearizability: operations behave as if on one copy, in real-time order |
| A, availability | Every request to a non-failed node eventually gets a response |
| P, partition tolerance | The system keeps its guarantee although messages between nodes can be lost |

Partitions happen whether you like it or not, so the choice is between C and A **during** one.

```text
   client1 --> [replica A]  ///partition///  [replica B] <-- client2
   write x=2 at A.  client2 reads x at B:
     CP: B returns an error or waits        (no stale data)
     AP: B returns the old x = 1            (answers, maybe wrong)
```

| Choice | Behavior | Suits |
|---|---|---|
| CP | The minority side stops serving | Locks, configuration, leader election |
| AP | All sides serve and reconcile later | Caches, shopping carts, sensor buffering |

PACELC (Daniel Abadi) adds the everyday half: else, with no partition, you still trade latency against consistency, because waiting for other replicas takes time.

## An embedded example

A device that keeps logging readings locally while offline and uploads later is choosing availability. It then owes a merge rule: unique IDs per reading, and deduplication on the server ([[idempotency-and-retries]]). A device that refuses to unlock a door without the server's confirmation is choosing consistency.

## Pitfalls

- "Pick two of three". A system spread over a network cannot opt out of partitions.
- Reading C as the C in database ACID (atomicity, consistency, isolation, durability). That one means application invariants.
- Labelling a whole product CP or AP. The behavior is often configurable per operation.
- Last-write-wins by wall-clock time, which silently drops updates when clocks disagree ([[clock-skew-and-logical-clocks]]).
- Calling a system "eventually consistent" without stating how conflicts are resolved. Eventual consistency says nothing about how stale a read can be.

## Related

[[distributed-systems-fallacies]] · [[consensus-basics]] · [[idempotency-and-retries]] · [[clock-skew-and-logical-clocks]] · [[message-queues-and-pubsub]] · [[fail-fast-vs-fail-safe]] · [[moc-networking]]
