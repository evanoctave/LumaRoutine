---
id: kb-osi-and-tcp-ip-models
title: "OSI and TCP/IP layer models"
type: note
domain: networking
tags: [networking, layers, osi]
difficulty: 1
status: draft
prerequisites: []
next: [kb-ethernet-and-mac, kb-ip-addressing-and-subnetting]
verified: false
updated: 2026-12-23
aliases: [OSI model, seven layers, encapsulation]
sources: [tb-6-11-tcp-ip-networking]
---

# OSI and TCP/IP layer models

A layer model splits networking into jobs, each using the service of the one below. The Internet (TCP/IP) model of RFC 1122 has four layers; the OSI (Open Systems Interconnection) reference model has seven. Engineers build with the first and borrow the numbers of the second ("a layer 2 switch", "a layer 7 proxy").

| OSI no. | OSI name | TCP/IP layer | Unit | Address | Examples |
|---|---|---|---|---|---|
| 7, 6, 5 | Application, Presentation, Session | Application | message | name, URL | HTTP, DNS, MQTT, TLS (placed loosely) |
| 4 | Transport | Transport | segment (TCP), datagram (UDP) | port | TCP, UDP |
| 3 | Network | Internet | packet | IP address | IPv4, IPv6, ICMP |
| 2 | Data link | Link | frame | MAC address | Ethernet, Wi-Fi |
| 1 | Physical | Link | symbol, bit | none | copper, fibre, radio |

Encapsulation: each layer prepends its header (Ethernet also appends a check sequence) and treats everything from above as opaque payload.

```
[Eth hdr 14][IPv4 hdr 20][TCP hdr 20][application data ...][FCS 4]
```

Addresses change at different rates along a path. MAC (Media Access Control) addresses are rewritten at every router hop; source and destination IP addresses stay the same end to end unless a translator rewrites them; ports belong to the two end hosts, again unless translated.

Debugging order, bottom up: link up, then IP address and route, then neighbour resolution, then transport port, then application protocol.

## Pitfalls

- Treating the model as a law. ARP, TLS and tunnels do not sit cleanly in one layer.
- Assuming a lower layer's integrity check protects data end to end. The Ethernet frame check is recomputed at each hop and does not cover corruption inside a router or host.
- Expecting message boundaries to survive every layer. TCP delivers a byte stream, so the application must delimit its own messages.
- Blaming the application for a link problem (or the reverse) without testing one layer at a time.

## Related

- [[ethernet-and-mac]]
- [[ip-addressing-and-subnetting]]
- [[tcp]]
- [[udp]]
- [[nat]]
- [[network-troubleshooting-tools]]
- [[sheet-tcp-ip-headers-and-ports]]
- [[procedure-debug-network-connectivity]]
- [[glossary-networking]]
