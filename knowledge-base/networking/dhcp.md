---
id: kb-dhcp
title: "DHCP: Dynamic Host Configuration Protocol"
type: note
domain: networking
tags: [networking, dhcp, configuration]
difficulty: 2
status: draft
prerequisites: [kb-ip-addressing-and-subnetting, kb-udp]
next: [kb-nat]
verified: false
updated: 2026-12-23
aliases: [Dynamic Host Configuration Protocol, lease, DORA]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# DHCP: Dynamic Host Configuration Protocol

DHCP (Dynamic Host Configuration Protocol, RFC 2131) leases a host its IP address, subnet mask, default gateway, DNS (Domain Name System) servers and lease time. The client has no address yet, so it starts by broadcasting over UDP: client port 68, server port 67.

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server
    C->>S: DISCOVER (broadcast)
    S->>C: OFFER (address and options)
    C->>S: REQUEST (broadcast, names the chosen server)
    S->>C: ACK (lease begins) or NAK
```

| Lease time point | Action |
|---|---|
| T1, default 50 percent | renew by unicast to the same server |
| T2, default 87.5 percent | rebind by broadcasting to any server |
| expiry | stop using the address |

Common options: 1 subnet mask, 3 router, 6 DNS servers, 12 host name, 51 lease time, 53 message type.

Broadcasts do not cross routers, so a server on another subnet needs a relay agent. A host that gets no answer may assign itself a `169.254.x.x` link-local address (RFC 3927): seeing one means DHCP failed. A DHCP reservation (fixed address per MAC, Media Access Control, address) is usually better than configuring a static address on the device. IPv6 uses router advertisements for stateless autoconfiguration, DHCPv6, or both.

```
sudo tcpdump -n -v -i eth0 'udp and (port 67 or port 68)'
```

## Pitfalls

- Choosing a static address inside the server's dynamic pool, producing a later duplicate.
- A second, unintended server (a spare home router) handing out a wrong gateway.
- Firmware that obtains a lease once and never renews, or blocks forever at boot when no server exists.
- Assuming a device keeps its address between boots; find it by name or discovery instead.
- Offering a lease from a lab server on a network you do not own.

## Related

- [[ip-addressing-and-subnetting]]
- [[udp]]
- [[arp]]
- [[dns]]
- [[nat]]
- [[routing-basics]]
- [[mdns-and-service-discovery]]
- [[procedure-debug-network-connectivity]]
