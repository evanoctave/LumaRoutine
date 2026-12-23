---
id: kb-udp
title: "UDP: User Datagram Protocol"
type: note
domain: networking
tags: [networking, udp, transport, datagram]
difficulty: 1
status: draft
prerequisites: [kb-ip-addressing-and-subnetting]
next: [kb-tcp-vs-udp-tradeoffs, kb-sockets-api]
verified: false
updated: 2026-12-23
aliases: [User Datagram Protocol, datagram]
sources: [tb-6-11-tcp-ip-networking, tb-6-12-socket-programming]
---

# UDP: User Datagram Protocol

UDP (User Datagram Protocol, RFC 768) adds ports and a checksum to IP and nothing else. Each send produces one datagram that arrives whole, once or several times, in any order, or not at all. There is no connection, retransmission, flow control or congestion control.

```
 0              16             31
 | source port   | dest port    |
 | length        | checksum     |   8-byte header, then payload
```

`length` counts header plus payload. The checksum is optional over IPv4 (0 means none) and required over IPv6 except for special tunnel cases.

| Payload limit | Bytes |
|---|---|
| absolute maximum over IPv4 | 65507 |
| unfragmented, 1500-byte MTU, IPv4 | 1472 |
| unfragmented, 1500-byte MTU, IPv6 | 1452 |

MTU is the maximum transmission unit of the link. A larger datagram is fragmented by IP, and losing any fragment loses the whole datagram.

Typical users: DNS, DHCP, time synchronization, mDNS, live audio and video, telemetry, and QUIC (which builds reliability on top). Broadcast and multicast work with UDP, not TCP.

If you need reliability over UDP you add: sequence numbers, acknowledgments, timeout with backoff, duplicate suppression, and a sending rate limit.

## Pitfalls

- Receiving into a buffer smaller than the datagram: the excess is silently discarded. Size for the largest legal message and reject oversized ones.
- Testing only on loopback or a quiet LAN, where loss and reordering hardly occur. Inject them (Linux `tc qdisc ... netem`).
- Sending as fast as the loop runs: the kernel or a switch drops the excess without telling you.
- Believing the source address. It is trivially spoofed; authenticate if it matters, and never send large replies to unverified senders.
- Waiting on `recvfrom` with no timeout for a reply that was lost.

## Related

- [[tcp]]
- [[tcp-vs-udp-tradeoffs]]
- [[sockets-api]]
- [[dns]]
- [[dhcp]]
- [[acknowledgement-and-retry]]
- [[snippet-udp-send-receive]]
- [[mdns-and-service-discovery]]
- [[time-synchronization]]
