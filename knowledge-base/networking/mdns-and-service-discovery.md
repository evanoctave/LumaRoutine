---
id: kb-mdns-and-service-discovery
title: "mDNS and service discovery"
type: note
domain: networking
tags: [networking, mdns, discovery]
difficulty: 2
status: draft
prerequisites: [kb-dns, kb-udp]
next: []
verified: false
updated: 2026-12-23
aliases: [multicast DNS, DNS-SD, zeroconf, Bonjour]
sources: [tb-6-13-application-protocols-and-mqtt, tb-4-27-wireless-and-embedded-networking]
---

# mDNS and service discovery

Multicast DNS (mDNS, RFC 6762) resolves names ending in `.local` with no DNS server: the question is multicast on the local link and the owner of the name answers. DNS-Based Service Discovery (DNS-SD, RFC 6763) uses DNS records on top to answer "which devices here offer this service?". Apple calls the combination Bonjour; on Linux it is usually provided by Avahi. It is how you reach `raspberrypi.local` without knowing the address [[dhcp|DHCP]] gave it.

## Constants

| Item | Value |
|---|---|
| Transport | [[udp|UDP]] port 5353 |
| IPv4 group | 224.0.0.251 |
| IPv6 group | ff02::fb |
| Scope | one link; routers do not forward it |

## Discovery chain

```text
PTR  _http._tcp.local.           -> Bench Sensor._http._tcp.local.
SRV  Bench Sensor._http._tcp...  -> port 80 on bench-sensor.local.
TXT  Bench Sensor._http._tcp...  -> path=/status
A    bench-sensor.local.         -> 192.0.2.23
```

The PTR record lists instances, SRV gives host and port, TXT carries `key=value` metadata, and A or AAAA gives the address. A client should use the port from SRV instead of assuming one.

## Commands

```sh
avahi-browse -art                       # Linux: browse all services and resolve them
avahi-resolve -n bench-sensor.local     # Linux: name to address
dns-sd -B _http._tcp                    # macOS: browse (stop with Ctrl-C)
dns-sd -G v4 bench-sensor.local         # macOS: name to address
```

ESP-IDF offers an `mdns` component for advertising a hostname and services.

## Pitfalls

- Expecting `.local` to work across subnets or [[vlans|VLANs]], or over most VPNs. It needs a reflector or ordinary DNS.
- Wi-Fi access points with client isolation or multicast filtering silently break discovery.
- A host [[firewall-basics|firewall]] blocking UDP 5353.
- `dig name.local` asks the configured unicast DNS server, so it fails even when mDNS works. Use the commands above.
- Two devices with the same name: the protocol renames one (for example with a numeric suffix), so identical firmware should derive a unique name from a device identifier such as part of the MAC address.
- Trusting whatever answers. mDNS has no authentication; verify identity at the application layer ([[tls-basics]]).

## Related

[[dns]] · [[udp]] · [[dhcp]] · [[ip-addressing-and-subnetting]] · [[wifi-basics]] · [[network-troubleshooting-tools]] · [[moc-networking]]
