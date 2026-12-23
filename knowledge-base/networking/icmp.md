---
id: kb-icmp
title: "ICMP: ping, unreachable and traceroute"
type: note
domain: networking
tags: [networking, icmp, ping, traceroute]
difficulty: 2
status: draft
prerequisites: [kb-ip-addressing-and-subnetting]
next: [kb-routing-basics]
verified: false
updated: 2026-12-23
aliases: [ping, traceroute, Internet Control Message Protocol, path MTU]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# ICMP: ping, unreachable and traceroute

ICMP (Internet Control Message Protocol; RFC 792 for IPv4, RFC 4443 for IPv6) carries error reports and diagnostics inside IP packets. It is how a router or host says why a packet was not delivered.

| ICMPv4 type / code | Meaning | ICMPv6 type |
|---|---|---|
| 8 / 0 | echo request | 128 |
| 0 / 0 | echo reply | 129 |
| 3 / 0, 3 / 1 | network, host unreachable | 1 |
| 3 / 3 | port unreachable | 1 |
| 3 / 4 | fragmentation needed but Don't Fragment set | 2 (Packet Too Big) |
| 11 / 0 | TTL (time to live) exceeded in transit | 3 |

`ping` sends echo requests and times the replies. `traceroute` sends probes with TTL 1, 2, 3 and so on; each router that drops one returns "time exceeded", revealing itself. Path MTU (maximum transmission unit) discovery depends on the 3 / 4 and Packet Too Big messages.

The IPv4, ICMP, UDP and TCP checksum is the 16-bit one's-complement sum of RFC 1071:

```c
#include <stddef.h>
#include <stdint.h>

uint16_t inet_checksum(const uint8_t *p, size_t len) /* len <= 65535 */
{
    uint32_t sum = 0;
    for (; len > 1; p += 2, len -= 2)
        sum += (uint32_t)((p[0] << 8) | p[1]);
    if (len == 1)
        sum += (uint32_t)p[0] << 8;
    while (sum >> 16)
        sum = (sum & 0xFFFFu) + (sum >> 16);
    return (uint16_t)~sum; /* store big-endian */
}
```

For the bytes `00 01 f2 03 f4 f5 f6 f7` this returns `0x220d`. TCP and UDP also include a pseudo-header with the IP addresses.

## Pitfalls

- Concluding a host is down because ping fails: firewalls often drop echo. Try the actual service port.
- Blocking all ICMP. This breaks path MTU discovery: handshakes succeed, then large transfers stall.
- Reading `* * *` in traceroute as a break. Many routers do not reply or rate-limit; look at whether later hops answer.
- Treating a high delay to a middle hop as the problem when the final destination is fast.

## Related

- [[ip-addressing-and-subnetting]]
- [[routing-basics]]
- [[udp]]
- [[tcp]]
- [[firewall-basics]]
- [[checksums-vs-crcs]]
- [[network-troubleshooting-tools]]
- [[procedure-debug-network-connectivity]]
