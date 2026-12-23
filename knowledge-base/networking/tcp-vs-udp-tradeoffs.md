---
id: kb-tcp-vs-udp-tradeoffs
title: "TCP versus UDP: how to choose"
type: note
domain: networking
tags: [networking, tcp, udp, design]
difficulty: 2
status: draft
prerequisites: [kb-tcp, kb-udp]
next: [kb-sockets-api]
verified: false
updated: 2026-12-23
aliases: [choosing a transport, head-of-line blocking]
sources: [tb-6-11-tcp-ip-networking, tb-6-12-socket-programming]
---

# TCP versus UDP: how to choose

Choose TCP (Transmission Control Protocol) when every byte must arrive in order and some delay is acceptable. Choose UDP (User Datagram Protocol) when a late value is worthless, when you need multicast, or when you will design your own reliability.

| Property | TCP | UDP |
|---|---|---|
| Unit | byte stream | datagram |
| Delivery, order | retransmitted, ordered | none |
| Setup | handshake, state on both ends | none |
| Flow and congestion control | yes | yours to provide |
| Multicast, broadcast | no | yes |
| Header | 20 to 60 bytes | 8 bytes |
| Encryption partner | TLS | DTLS, QUIC |

| Workload | Sensible choice |
|---|---|
| firmware image download, file transfer | TCP with TLS (Transport Layer Security) |
| configuration API, web service | TCP (HTTP) |
| sensor telemetry to a broker | MQTT over TCP |
| periodic state where only the newest matters | UDP with a sequence number |
| discovery on a LAN | UDP multicast |

The deciding effect is head-of-line blocking: when one TCP segment is lost, later bytes that already arrived are held until the retransmission succeeds. For a 100 Hz position stream that means a freeze followed by a burst of stale samples, while UDP simply skips one.

On a microcontroller, weigh memory too: a TCP stack such as lwIP needs send and receive buffers and timers per connection, and each connection sits in TIME-WAIT or retry states you must budget for.

## Pitfalls

- Picking UDP "for speed" and then rebuilding a worse TCP. Bulk transfer is where TCP is strong.
- Picking TCP and assuming nothing is lost. A broken connection leaves you not knowing what the peer processed; you still need application acknowledgments and idempotent commands.
- Using UDP across networks you do not control without handling NAT timeouts and firewalls that block it.
- Sending UDP telemetry without sequence numbers, so loss and reordering are invisible.
- Ignoring security: neither protocol encrypts or authenticates anything.

## Related

- [[tcp]]
- [[udp]]
- [[sockets-api]]
- [[mqtt]]
- [[tls-basics]]
- [[idempotency-and-retries]]
- [[websockets]]
- [[nat]]
- [[heartbeat-and-liveness]]
