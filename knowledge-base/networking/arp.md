---
id: kb-arp
title: "ARP: Address Resolution Protocol"
type: note
domain: networking
tags: [networking, arp, neighbour]
difficulty: 2
status: draft
prerequisites: [kb-ethernet-and-mac, kb-ip-addressing-and-subnetting]
next: [kb-routing-basics]
verified: false
updated: 2026-12-23
aliases: [Address Resolution Protocol, neighbour table, gratuitous ARP]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# ARP: Address Resolution Protocol

ARP (Address Resolution Protocol, RFC 826) finds the MAC (Media Access Control) address that owns an IPv4 address on the local link, so that an IP packet can be put in an Ethernet frame. The sender resolves the destination if it is on the same subnet, otherwise the next-hop router.

```mermaid
sequenceDiagram
    participant A as A 192.0.2.10
    participant B as B 192.0.2.20
    A->>B: ARP request (broadcast) who has 192.0.2.20? tell 192.0.2.10
    B->>A: ARP reply (unicast) 192.0.2.20 is at B's MAC
```

For Ethernet and IPv4 the ARP message is 28 bytes, carried with EtherType 0x0806 (not inside IP):

| Field | Bytes | Value |
|---|---|---|
| hardware type | 2 | 1 (Ethernet) |
| protocol type | 2 | 0x0800 |
| address lengths | 1 + 1 | 6, 4 |
| operation | 2 | 1 request, 2 reply |
| sender MAC, sender IP | 6 + 4 | |
| target MAC, target IP | 6 + 4 | target MAC ignored in a request |

Results are cached and expire. A gratuitous ARP announces the sender's own address, used to update caches after a failover or address change. IPv6 does not use ARP; it uses NDP (Neighbor Discovery Protocol, RFC 4861) over ICMPv6.

On Linux, `ip neigh show` lists the cache. `FAILED` or `INCOMPLETE` for an address on your subnet means nothing answered: wrong address, device off, different VLAN, or link fault.

```
ip neigh show
sudo tcpdump -n -e -i eth0 arp
```

## Pitfalls

- Looking for a remote server's MAC address in the table. Only on-link neighbours appear; remote traffic uses the router's MAC.
- Duplicate IP addresses: two hosts answer, and connectivity flaps as the cache alternates.
- Trusting ARP. It has no authentication, so any host on the segment can claim an address (ARP spoofing); protect with TLS above and switch features below.
- A swapped board keeps the old IP but has a new MAC, and a peer with a stale or static entry keeps sending to the old one.

## Related

- [[ethernet-and-mac]]
- [[ip-addressing-and-subnetting]]
- [[icmp]]
- [[routing-basics]]
- [[dhcp]]
- [[vlans]]
- [[procedure-debug-network-connectivity]]
- [[network-troubleshooting-tools]]
