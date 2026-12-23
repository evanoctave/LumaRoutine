---
id: kb-routing-basics
title: "Routing basics"
type: note
domain: networking
tags: [networking, routing, gateway]
difficulty: 2
status: draft
prerequisites: [kb-ip-addressing-and-subnetting, kb-arp]
next: [kb-nat]
verified: false
updated: 2026-12-23
aliases: [routing table, default gateway, longest prefix match]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# Routing basics

Routing is choosing, for each IP (Internet Protocol) packet, the interface and next hop toward its destination. Every host and router looks the destination up in a table and takes the entry with the longest matching prefix; `0.0.0.0/0` (IPv6 `::/0`) is the default route that matches when nothing else does.

| Destination | Next hop | Interface |
|---|---|---|
| 192.168.1.0/24 | on link | eth0 |
| 10.8.0.0/16 | 192.168.1.2 | eth0 |
| default | 192.168.1.1 | eth0 |

`10.8.3.4` takes the /16 entry; `203.0.113.9` takes the default.

At each router: look up the next hop, decrement the TTL (time to live; hop limit in IPv6) and drop at zero, build a new link-layer frame addressed to the next hop's MAC (Media Access Control) address. IP addresses are unchanged unless NAT applies. Metrics break ties between equal prefixes.

Tables are filled by directly connected subnets, static configuration, DHCP, IPv6 router advertisements, or routing protocols: OSPF (Open Shortest Path First) inside an organisation, BGP (Border Gateway Protocol) between networks.

```
ip route show
ip -6 route show
ip route get 203.0.113.9      # which route and source address would be used
sudo ip route add 10.8.0.0/16 via 192.168.1.2
```

On macOS use `netstat -rn` and `route -n get <address>`. Linux forwards between interfaces only if `net.ipv4.ip_forward` is 1.

## Pitfalls

- Forgetting the return route. Requests arrive, replies go elsewhere and ping looks like total failure; capture at the far end to see it.
- A gateway that is not inside the interface's subnet.
- A VPN (virtual private network) or container bridge that claims a range overlapping the lab network and silently captures its traffic.
- Two interfaces on the same subnet, so replies leave by the unexpected one.
- Commands added with `ip route add` vanish at reboot.

## Related

- [[ip-addressing-and-subnetting]]
- [[arp]]
- [[icmp]]
- [[nat]]
- [[dhcp]]
- [[vlans]]
- [[procedure-debug-network-connectivity]]
- [[network-troubleshooting-tools]]
