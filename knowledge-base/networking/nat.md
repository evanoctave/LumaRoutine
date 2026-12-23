---
id: kb-nat
title: "NAT: Network Address Translation"
type: note
domain: networking
tags: [networking, nat, firewall]
difficulty: 2
status: draft
prerequisites: [kb-ip-addressing-and-subnetting, kb-routing-basics]
next: [kb-websockets]
verified: false
updated: 2026-12-23
aliases: [Network Address Translation, port forwarding, NAPT, CGNAT]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# NAT: Network Address Translation

NAT (Network Address Translation) rewrites addresses as packets cross a router. The common form, NAPT (network address and port translation), lets many private hosts share one public IPv4 address by also rewriting source ports and remembering the mapping.

| Inside | On the Internet | Remote |
|---|---|---|
| 192.168.1.10:51000 | 203.0.113.5:40001 | 198.51.100.7:443 |
| 192.168.1.11:51000 | 203.0.113.5:40002 | 198.51.100.7:443 |

Consequences:

- Outbound connections work; replies match the table entry.
- Unsolicited inbound packets have no entry and are dropped. To host a service you configure port forwarding, or the inside device connects outward to a broker, relay or virtual private network.
- Entries expire when idle. RFC 4787 requires at least 2 minutes for UDP mappings, but deployed devices are often shorter, so long-lived flows send keepalives.
- With carrier-grade NAT (CGNAT, shared range 100.64/10) there is a second translator you do not control, and port forwarding on your router does not help.

Peer-to-peer traversal uses STUN (discover your public mapping) and TURN (relay when direct fails).

NAT is not a firewall by design. It happens to block unsolicited inbound IPv4, but IPv6 hosts usually have globally routable addresses and need explicit filtering.

On a Linux router the translation is configured with nftables or iptables (masquerade) and requires IP forwarding enabled.

## Pitfalls

- Putting a device's private address in a message or configuration that the remote side must connect back to.
- An MQTT or WebSocket session that "randomly" dies after idle minutes: the mapping expired and neither end was told. Use an application keepalive.
- Testing port forwarding from inside the LAN (local area network): many routers do not loop it back, so test from outside.
- Exposing a development board to the Internet with a forwarded port and default password.

## Related

- [[ip-addressing-and-subnetting]]
- [[routing-basics]]
- [[heartbeat-and-liveness]]
- [[firewall-basics]]
- [[mqtt]]
- [[websockets]]
- [[ssh-essentials]]
- [[cgroups-and-namespaces]]
