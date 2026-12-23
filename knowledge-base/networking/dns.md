---
id: kb-dns
title: "DNS: Domain Name System"
type: note
domain: networking
tags: [networking, dns, names]
difficulty: 2
status: draft
prerequisites: [kb-udp]
next: [kb-mdns-and-service-discovery]
verified: false
updated: 2026-12-23
aliases: [Domain Name System, resolver, A record, TTL]
sources: [tb-6-11-tcp-ip-networking, tb-6-14-network-troubleshooting]
---

# DNS: Domain Name System

DNS (Domain Name System, RFC 1034 and RFC 1035) is a distributed, cached database mapping names to records. A host's stub resolver asks a recursive resolver, which walks the hierarchy (root, top-level domain, authoritative server) and caches each answer for its TTL (time to live) in seconds.

| Record | Holds |
|---|---|
| A | IPv4 address |
| AAAA | IPv6 address |
| CNAME | alias to another name |
| NS | authoritative servers for a zone |
| MX | mail exchanger |
| PTR | address to name (reverse lookup) |
| TXT | free text |
| SRV | host and port of a service |
| SOA | zone parameters |

Transport is port 53, UDP for most queries and TCP for large or truncated answers. Classic UDP replies are limited to 512 bytes unless EDNS(0), the extension mechanism of RFC 6891, is used. A label is at most 63 octets and a whole name 255.

```
dig example.com A
dig +trace example.com
dig @192.0.2.53 device.example.com AAAA
getent hosts example.com        # Linux: what programs see via the system resolver
```

`dig` queries DNS servers directly; applications calling `getaddrinfo` also consult `/etc/hosts`, search domains, local caches and possibly multicast DNS. When the two disagree, that difference is the clue.

| Reply status | Meaning |
|---|---|
| NOERROR with no answer | name exists, no record of that type |
| NXDOMAIN | name does not exist |
| SERVFAIL | resolver could not get a valid answer |
| REFUSED | server will not answer you |

## Pitfalls

- Changing a record and expecting it at once. Old answers live until the TTL expires, and negative answers are cached too.
- Resolving once at boot and keeping the address forever on a long-running device; or resolving in a time-critical loop, since a lookup can block for seconds.
- Using `.local` for ordinary DNS names; it is reserved for multicast DNS.
- "The network is down" when only DNS is: test by address as well as by name.
- Trusting unauthenticated answers for security; verify the server with TLS certificates.

## Related

- [[udp]]
- [[mdns-and-service-discovery]]
- [[dhcp]]
- [[sockets-api]]
- [[tls-basics]]
- [[network-troubleshooting-tools]]
- [[procedure-debug-network-connectivity]]
