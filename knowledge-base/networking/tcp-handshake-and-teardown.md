---
id: kb-tcp-handshake-and-teardown
title: "TCP handshake, teardown and states"
type: note
domain: networking
tags: [networking, tcp, time-wait]
difficulty: 3
status: draft
prerequisites: [kb-tcp]
next: [kb-tcp-flow-and-congestion-control]
verified: false
updated: 2026-12-23
aliases: [three-way handshake, TIME-WAIT, CLOSE-WAIT, RST]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# TCP handshake, teardown and states

A TCP (Transmission Control Protocol) connection opens with three segments that exchange initial sequence numbers, and closes with a FIN and an acknowledgment in each direction. SYN and FIN each consume one sequence number.

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server (LISTEN)
    C->>S: SYN seq=x
    S->>C: SYN+ACK seq=y ack=x+1
    C->>S: ACK ack=y+1
    Note over C,S: ESTABLISHED, data flows
    C->>S: FIN seq=u (C: FIN-WAIT-1)
    S->>C: ACK ack=u+1 (S: CLOSE-WAIT, C: FIN-WAIT-2)
    S->>C: FIN seq=v (S: LAST-ACK)
    C->>S: ACK ack=v+1 (C: TIME-WAIT, S: CLOSED)
```

FIN means "I will send no more"; the other direction stays open until it too sends FIN (`shutdown(fd, SHUT_WR)` does this deliberately). RST aborts immediately and discards data in flight.

| Observation | Likely meaning |
|---|---|
| connect fails "connection refused" | host answered RST: nothing listening, or a firewall rejecting |
| connect times out | SYN or reply lost or silently dropped |
| many `SYN-SENT` | peer or path not answering |
| many `CLOSE-WAIT` | your program got FIN but never called `close` |
| many `TIME-WAIT` | this side closed first; normal |

TIME-WAIT lasts twice the maximum segment lifetime (Linux uses 60 seconds) so that a lost final ACK can be answered and old segments die before the same address pair is reused. Inspect with `ss -tan`.

## Pitfalls

- Restarting a server and getting "address already in use": set `SO_REUSEADDR` before `bind`.
- Leaking sockets when `recv` returns 0. That is the orderly end of stream; close the descriptor.
- Writing after the peer closed raises `SIGPIPE`, which kills the process by default. Ignore the signal and handle the `EPIPE` error.
- Calling `close` with unread received data: Linux sends RST, so the peer may lose data you had just sent.
- Blocking `connect` with no time limit: the default retry period can exceed a minute.

## Related

- [[tcp]]
- [[tcp-flow-and-congestion-control]]
- [[sockets-api]]
- [[signals]]
- [[firewall-basics]]
- [[network-troubleshooting-tools]]
- [[procedure-debug-network-connectivity]]
- [[nat]]
