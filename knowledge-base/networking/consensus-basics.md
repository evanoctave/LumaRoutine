---
id: kb-consensus-basics
title: "Consensus basics"
type: note
domain: networking
tags: [networking, distributed-systems, raft]
difficulty: 4
status: draft
prerequisites: [kb-cap-theorem]
next: []
verified: false
updated: 2026-12-23
aliases: [Raft, Paxos, quorum]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Consensus basics

Consensus is getting several machines to agree on one value, or one ordered log of commands, even though some of them crash and messages are delayed or lost. A replicated log applied to identical deterministic [[state-machines|state machines]] keeps the copies identical. Raft (Diego Ongaro and John Ousterhout, 2014) and Paxos (Leslie Lamport) are the standard algorithms for crash faults.

## Majority quorums

A decision needs a majority of the $N$ voters. Any two majorities share at least one node, so two conflicting decisions cannot both be made.

| Voters $N$ | Quorum $\lfloor N/2 \rfloor + 1$ | Crashed nodes tolerated |
|---|---|---|
| 1 | 1 | 0 |
| 2 | 2 | 0 |
| 3 | 2 | 1 |
| 4 | 3 | 1 |
| 5 | 3 | 2 |

Tolerating $f$ crash faults needs $2f+1$ nodes; tolerating $f$ Byzantine (arbitrary or malicious) faults needs $3f+1$.

## Raft in one picture

```mermaid
stateDiagram-v2
    [*] --> Follower
    Follower --> Candidate: election timeout
    Candidate --> Leader: votes from a majority
    Candidate --> Follower: sees current leader or newer term
    Leader --> Follower: sees newer term
```

A **term** is a numbered election period with at most one leader. The leader appends client commands to its log and replicates them; an entry from the current term is committed once stored on a majority. Randomized election timeouts make repeated split votes unlikely.

## Limits

The FLP result (Fischer, Lynch and Paterson, 1985) shows that in a fully asynchronous system no deterministic algorithm can guarantee termination if even one process may crash. Practical algorithms stay **safe** always and make **progress** when timing behaves well enough.

## Pitfalls

- Two nodes with automatic failover: during a partition neither has a majority, and "take over anyway" produces two writers (split brain).
- Expecting more voters to make writes faster. Each write waits for a larger quorum.
- Using a timeout-based lock as proof of exclusivity. A paused process can resume after its lease expired; the storage should reject old requests using an increasing fencing token.
- Acknowledging before the entry is durable on disk ([[flash-memory-and-wear]]).
- Implementing it yourself for production. Use a maintained implementation (etcd uses Raft).

## Related

[[cap-theorem]] · [[distributed-systems-fallacies]] · [[clock-skew-and-logical-clocks]] · [[heartbeat-and-liveness]] · [[message-queues-and-pubsub]] · [[state-machines]] · [[moc-networking]]
