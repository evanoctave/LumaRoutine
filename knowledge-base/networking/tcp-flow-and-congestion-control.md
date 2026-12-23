---
id: kb-tcp-flow-and-congestion-control
title: "TCP flow control and congestion control"
type: note
domain: networking
tags: [networking, tcp, congestion, latency]
difficulty: 3
status: draft
prerequisites: [kb-tcp, kb-tcp-handshake-and-teardown]
next: [kb-backpressure]
verified: false
updated: 2026-12-23
aliases: [receive window, congestion window, slow start, Nagle algorithm, bandwidth-delay product]
sources: [tb-6-11-tcp-ip-networking]
---

# TCP flow control and congestion control

Flow control protects the receiver: it advertises a receive window (rwnd). Congestion control protects the network: the sender keeps its own congestion window (cwnd). Unacknowledged data is limited to

$$\text{in flight} \le \min(\text{cwnd}, \text{rwnd}), \qquad \text{throughput} \le \frac{\text{window}}{\text{RTT}}$$

RTT is round-trip time. To fill a path the window must reach the bandwidth-delay product: 100 Mbit/s with 50 ms RTT needs $12.5\times10^6 \times 0.05 = 625$ kB. The 16-bit window field stops at 65535 bytes unless the window scale option (RFC 7323) was agreed in the handshake.

Classic (Reno, RFC 5681) behaviour:

| Phase or event | cwnd |
|---|---|
| slow start | grows about one MSS (maximum segment size) per ACK: doubles each RTT |
| congestion avoidance (above ssthresh) | about one MSS per RTT |
| 3 duplicate ACKs | fast retransmit, roughly halve |
| retransmission timeout (RTO) | back to 1 MSS, slow start again |

Linux normally uses CUBIC (RFC 9438), which grows differently but also treats loss as congestion; BBR estimates bandwidth and delay instead. RFC 6298 derives the timeout from smoothed RTT: $\text{RTO} = \text{SRTT} + \max(G, 4\,\text{RTTVAR})$, where $G$ is clock granularity, doubling on each expiry.

Latency trap: Nagle's algorithm holds a small segment while earlier data is unacknowledged, and delayed ACK holds the acknowledgment hoping to piggyback it. A write, write, read pattern then stalls for tens to hundreds of milliseconds. Fix by writing each message with one call, or set `TCP_NODELAY`.

```c
#define _POSIX_C_SOURCE 200809L
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>

int disable_nagle(int fd)
{
    int on = 1;
    return setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
}
```

## Pitfalls

- Buying bandwidth to fix a latency-bound transfer: short transfers are dominated by handshake and slow start.
- Expecting good throughput on a lossy radio link: TCP reads loss as congestion and slows down.
- A slow reader closes the window and `send` blocks; in a single-threaded peer pair that both send before reading, this deadlocks.
- Sprinkling `TCP_NODELAY` over code that writes a few bytes at a time, which floods the link with tiny packets.

## Related

- [[tcp]]
- [[tcp-handshake-and-teardown]]
- [[backpressure]]
- [[tcp-vs-udp-tradeoffs]]
- [[sockets-api]]
- [[flow-control]]
- [[network-troubleshooting-tools]]
