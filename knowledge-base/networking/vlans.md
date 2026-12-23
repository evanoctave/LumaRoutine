---
id: kb-vlans
title: "VLANs: virtual local area networks"
type: note
domain: networking
tags: [networking, vlan, ethernet, switching]
difficulty: 2
status: draft
prerequisites: [kb-ethernet-and-mac, kb-ip-addressing-and-subnetting]
next: [kb-routing-basics]
verified: false
updated: 2026-12-23
aliases: [802.1Q, trunk port, access port, tagged frame]
sources: [tb-6-11-tcp-ip-networking]
---

# VLANs: virtual local area networks

A VLAN (virtual local area network, IEEE 802.1Q) splits one physical switched network into separate broadcast domains. Hosts in different VLANs cannot exchange frames directly; a router or layer 3 switch must forward between them, which is where filtering rules go.

A tagged frame carries 4 extra bytes after the source address:

```
| dst 6 | src 6 | 0x8100 | PCP 3 bits, DEI 1, VID 12 bits | type 2 | payload | FCS 4 |
```

PCP is priority code point, DEI drop eligible indicator, VID the VLAN identifier (1 to 4094; 0 means priority tag only, 4095 is reserved), FCS the frame check sequence. The maximum frame grows from 1518 to 1522 bytes.

| Port type | Carries | Typical use |
|---|---|---|
| access | one VLAN, untagged on the wire | end devices |
| trunk | several VLANs, tagged | switch to switch, switch to router or hypervisor |
| native (on a trunk) | the VLAN that travels untagged | keep identical on both ends |

The usual plan is one IP subnet per VLAN, for example separate trusted, IoT (Internet of Things) and lab networks.

Linux subinterface for VLAN 20 on a trunk port:

```
sudo ip link add link eth0 name eth0.20 type vlan id 20
sudo ip addr add 192.0.2.10/24 dev eth0.20
sudo ip link set eth0.20 up
```

## Pitfalls

- Plugging an end device into a trunk port, or a tagging host into an access port: link light on, no traffic.
- Allowing a VLAN on one end of a trunk only, or mismatched native VLANs that leak traffic between segments.
- Expecting broadcast-based discovery (mDNS, ARP) to cross VLANs; it needs a reflector or different design.
- Treating VLANs as security while the inter-VLAN router permits everything.
- Changing the management VLAN remotely and locking yourself out of the switch.
- Capturing on an interface whose hardware strips the tag, then concluding frames are untagged.

## Related

- [[ethernet-and-mac]]
- [[ip-addressing-and-subnetting]]
- [[routing-basics]]
- [[arp]]
- [[mdns-and-service-discovery]]
- [[firewall-basics]]
- [[network-troubleshooting-tools]]
