---
id: kb-distributed-systems-fallacies
title: "Fallacies of distributed computing"
type: note
domain: networking
tags: [networking, distributed-systems, design]
difficulty: 2
status: draft
prerequisites: []
next: [kb-idempotency-and-retries]
verified: false
updated: 2026-12-23
aliases: [distributed systems fallacies, eight fallacies]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Fallacies of distributed computing

The fallacies of distributed computing are eight assumptions that feel true when everything runs on one desk and are false across a network. They come from engineers at Sun Microsystems (usually credited to L. Peter Deutsch and others, with the eighth attributed to James Gosling). Use them as a design review checklist for any system of two or more communicating machines, including a sensor node and its server.

## The list

| Fallacy | What actually happens | Design response |
|---|---|---|
| The network is reliable | Loss, resets, partitions | Timeouts, [[idempotency-and-retries]] |
| Latency is zero | Each round trip costs time | Batch, avoid chatty protocols, set deadlines |
| Bandwidth is infinite | Links saturate | Smaller payloads, [[backpressure]] |
| The network is secure | Others can read, forge, replay | [[tls-basics]], authenticate, validate input |
| Topology does not change | Addresses and routes move | Names and [[mdns-and-service-discovery|discovery]], not fixed IPs |
| There is one administrator | Firewalls and policies differ | Document dependencies; log usefully |
| Transport cost is zero | Serialization, energy, data fees | Measure; budget radio time |
| The network is homogeneous | Different byte order, versions, MTUs | [[serialization-and-byte-order]], [[protocol-versioning]] |

## The key consequence: timeouts are ambiguous

```text
client -> request -> server
client <-    X    <- server
```

When no reply arrives the client cannot tell whether the request was lost, the server is slow or dead, the work was done and the reply was lost, or the request is still in flight. A function call has one outcome that the caller knows; a remote call has a third: **unknown**. Code must handle it explicitly.

## Pitfalls

- A blocking `recv()` with no timeout: one silent peer hangs the program ([[sockets-api]], [[epoll-and-io-multiplexing]]).
- Testing only on localhost, where loss and delay are near zero. Unplug the cable, kill the server mid-request, and inject delay and loss with Linux `tc netem` on a test machine you own.
- Treating [[tcp|TCP]] delivery as application success. An acknowledged byte reached the peer's kernel, not necessarily its application or disk.
- Making a chain of synchronous calls, so availability multiplies: two services at 99% that are both required and fail independently give about 98%.
- Treating "I cannot reach it" as "it is dead" and starting a second writer ([[consensus-basics]]).
- Firmware that stops its control loop while waiting for the network.

## Related

[[cap-theorem]] · [[consensus-basics]] · [[idempotency-and-retries]] · [[backpressure]] · [[clock-skew-and-logical-clocks]] · [[heartbeat-and-liveness]] · [[circuit-breaker-pattern]] · [[moc-networking]]
