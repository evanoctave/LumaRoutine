---
id: kb-ethernet-and-mac
title: "Ethernet frames and MAC addresses"
type: note
domain: networking
tags: [networking, ethernet, mac, mtu]
difficulty: 2
status: draft
prerequisites: [kb-osi-and-tcp-ip-models]
next: [kb-arp, kb-vlans]
verified: false
updated: 2026-12-23
aliases: [MAC address, Ethernet frame, switching, MTU]
sources: [tb-6-11-tcp-ip-networking]
---

# Ethernet frames and MAC addresses

Ethernet (IEEE 802.3) moves frames between stations on one link or switched segment, addressed by 48-bit MAC (Media Access Control) addresses. A switch learns which port each source address is on and forwards by destination address; unknown, broadcast and (by default) multicast destinations are flooded to all ports of the broadcast domain.

```
| preamble 7 | SFD 1 || dst 6 | src 6 | type/len 2 | payload 46..1500 | FCS 4 || gap 12 |
                      |<------------ frame: 64..1518 bytes ------------>|
```

SFD is the start frame delimiter; FCS is the frame check sequence, a 32-bit cyclic redundancy check. A type field of 0x0600 or more is an EtherType; 1500 or less is a length (IEEE 802.3 form).

| EtherType | Payload |
|---|---|
| 0x0800 | IPv4 |
| 0x0806 | ARP |
| 0x8100 | IEEE 802.1Q VLAN tag |
| 0x86DD | IPv6 |

In the first address byte, bit 0 set means group (multicast) and bit 1 set means locally administered. `ff:ff:ff:ff:ff:ff` is broadcast.

The MTU (maximum transmission unit) is the largest layer 3 packet a frame carries, normally 1500 bytes. Best-case TCP payload rate on 100 Mbit/s with a 1500-byte MTU and no IP or TCP options:

$$100 \times \frac{1460}{1500 + 14 + 4 + 8 + 12} = 100 \times \frac{1460}{1538} \approx 94.9\ \text{Mbit/s}$$

A microcontroller with an Ethernet MAC peripheral still needs an external PHY (physical layer transceiver), usually wired by MII or RMII (Media Independent Interface, reduced form). The STM32F446 has no Ethernet MAC; check the datasheet of any part you choose.

## Pitfalls

- Expecting a capture to show the preamble or FCS. Network cards normally strip them, and a transmitted frame captured on the sending host can look shorter than 64 bytes because padding is added later.
- Casting a receive buffer to a header struct: multi-byte fields are big-endian, and the IP header after 14 bytes is not 4-byte aligned.
- Enabling jumbo frames on only some devices of a segment: large frames vanish while small ones pass.
- Duplicated MAC addresses on home-made or cloned devices, which makes the switch move the address between ports.

## Related

- [[osi-and-tcp-ip-models]]
- [[arp]]
- [[vlans]]
- [[ip-addressing-and-subnetting]]
- [[crc]]
- [[endianness]]
- [[struct-padding-and-alignment]]
- [[wifi-basics]]
