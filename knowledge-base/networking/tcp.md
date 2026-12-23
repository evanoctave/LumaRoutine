---
id: kb-tcp
title: "TCP: Transmission Control Protocol"
type: note
domain: networking
tags: [networking, tcp, transport]
difficulty: 2
status: draft
prerequisites: [kb-ip-addressing-and-subnetting]
next: [kb-tcp-handshake-and-teardown, kb-tcp-flow-and-congestion-control]
verified: false
updated: 2026-12-23
aliases: [Transmission Control Protocol, byte stream, sequence numbers]
sources: [tb-6-11-tcp-ip-networking, tb-6-12-socket-programming]
---

# TCP: Transmission Control Protocol

TCP (Transmission Control Protocol, RFC 9293) gives two programs a reliable, ordered, bidirectional byte stream over unreliable IP packets. A connection is identified by the four values source address, source port, destination address, destination port.

| Header field | Bits | Role |
|---|---|---|
| source, destination port | 16 + 16 | which endpoints |
| sequence number | 32 | position of the first data byte |
| acknowledgment number | 32 | next byte expected (cumulative) |
| data offset | 4 | header length in 32-bit words (20 to 60 bytes) |
| flags | 8 | CWR ECE URG ACK PSH RST SYN FIN |
| window | 16 | free receive buffer, before scaling |
| checksum, urgent pointer | 16 + 16 | integrity, rarely used urgent data |

Mechanisms: sequence numbers reorder and deduplicate; acknowledgments plus retransmission recover losses; the receive window stops the sender overrunning the receiver; congestion control stops it overrunning the network. The MSS (maximum segment size) is the payload per segment, 1460 bytes for IPv4 on a 1500-byte link without options.

Because it is a stream, one `send` may arrive as several `recv` results, or several sends as one. Frame messages yourself, for instance with a length prefix, and read until you have the whole amount:

```c
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>

/* 0 on success, -1 on error or if the peer closed early */
int recv_exact(int fd, void *buf, size_t len)
{
    unsigned char *p = buf;
    while (len > 0) {
        ssize_t n = recv(fd, p, len, 0);
        if (n > 0) {
            p += n;
            len -= (size_t)n;
        } else if (n == 0 || errno != EINTR) {
            return -1;
        }
    }
    return 0;
}
```

## Pitfalls

- Assuming one `recv` equals one message. It often holds on loopback and fails on a real network.
- Treating a successful `send` as delivery. It only means the kernel accepted the bytes; an application-level reply is the proof.
- Expecting a dead peer to be noticed. An idle connection can stay "established" indefinitely; use heartbeats or timeouts.
- Trusting a length prefix without bounding it before allocating or reading.

## Related

- [[tcp-handshake-and-teardown]]
- [[tcp-flow-and-congestion-control]]
- [[udp]]
- [[tcp-vs-udp-tradeoffs]]
- [[sockets-api]]
- [[packet-framing-strategies]]
- [[heartbeat-and-liveness]]
- [[sheet-tcp-ip-headers-and-ports]]
