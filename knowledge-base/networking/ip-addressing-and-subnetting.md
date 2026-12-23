---
id: kb-ip-addressing-and-subnetting
title: "IP addressing and subnetting"
type: note
domain: networking
tags: [networking, ip, ipv4, ipv6, cidr]
difficulty: 2
status: draft
prerequisites: [kb-osi-and-tcp-ip-models, kb-bitwise-operations]
next: [kb-routing-basics, kb-arp]
verified: false
updated: 2026-12-23
aliases: [CIDR, subnet mask, netmask, prefix length]
sources: [tb-6-11-tcp-ip-networking]
---

# IP addressing and subnetting

An IP (Internet Protocol) address identifies an interface; its prefix length says how many leading bits name the subnet. CIDR (Classless Inter-Domain Routing) notation `a.b.c.d/n` carries both. A destination inside your subnet is reached directly; anything else goes to a router.

$$\text{network} = \text{address} \wedge \text{mask}, \qquad \text{usable IPv4 hosts} = 2^{32-n} - 2 \quad (n \le 30)$$

The two excluded addresses are the network and broadcast addresses. `/31` (RFC 3021, point-to-point links) and `/32` (single host) are exceptions.

| Prefix | Mask | Addresses |
|---|---|---|
| /16 | 255.255.0.0 | 65536 |
| /24 | 255.255.255.0 | 256 |
| /26 | 255.255.255.192 | 64 |
| /30 | 255.255.255.252 | 4 |

Example: `192.0.2.77/26` has network `192.0.2.64`, broadcast `192.0.2.127`, hosts `.65` to `.126`.

```c
#include <stdint.h>

/* prefix 0..32; shifting a 32-bit value by 32 is undefined, hence the test */
uint32_t prefix_mask(unsigned prefix)
{
    return prefix == 0 ? 0u : UINT32_MAX << (32u - prefix);
}

int same_subnet(uint32_t a, uint32_t b, unsigned prefix) /* host byte order */
{
    return ((a ^ b) & prefix_mask(prefix)) == 0;
}
```

| IPv4 range | Meaning |
|---|---|
| 10/8, 172.16/12, 192.168/16 | private (RFC 1918) |
| 100.64/10 | carrier-grade NAT shared space |
| 127/8 | loopback |
| 169.254/16 | link-local, self-assigned |
| 224/4 | multicast |
| 192.0.2/24, 198.51.100/24, 203.0.113/24 | documentation examples |

IPv6 addresses are 128 bits, written as hexadecimal groups with one run of zeros shortened to `::`. Subnets are normally `/64`. `::1` is loopback, `fe80::/10` link-local, `fc00::/7` unique local, `ff00::/8` multicast, `2001:db8::/32` documentation. IPv6 has no broadcast.

## Pitfalls

- Mismatched masks on two hosts: one direction works through the router or not at all, the other goes direct.
- Using a link-local IPv6 address without the interface (`fe80::1%eth0`).
- Comparing `in_addr.s_addr` (network byte order) with host-order masks.
- A server bound to `127.0.0.1` is unreachable from other machines; `0.0.0.0` listens on all IPv4 interfaces.

## Related

- [[routing-basics]]
- [[arp]]
- [[dhcp]]
- [[nat]]
- [[endianness]]
- [[bitwise-operations]]
- [[vlans]]
- [[sheet-tcp-ip-headers-and-ports]]
