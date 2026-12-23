---
id: kb-usb-basics
title: "USB (Universal Serial Bus) basics"
type: note
domain: embedded
tags: [usb, serial, protocols]
difficulty: 3
status: draft
prerequisites: [uart]
next: []
verified: false
updated: 2026-12-23
aliases: [USB, CDC ACM]
sources: [tb-4-14-usb-fundamentals]
---

# USB (Universal Serial Bus) basics

USB (Universal Serial Bus) is a host-controlled, packet-based bus: the host initiates every transfer and a device only answers. A device describes itself with descriptors, and the operating system picks a driver from them during enumeration.

## Speeds

| Name | Signalling rate | Device identifies itself by |
|---|---|---|
| Low speed | 1.5 Mbit/s | 1.5 kΩ pull-up on D- |
| Full speed | 12 Mbit/s | 1.5 kΩ pull-up on D+ |
| High speed | 480 Mbit/s | starts as full speed, then negotiates |

These rates include protocol overhead; payload throughput is lower.

## Transfer types

| Type | For | Guarantee |
|---|---|---|
| Control | setup and configuration (endpoint 0) | delivery, retried |
| Bulk | large data (storage, serial) | delivery, no timing |
| Interrupt | small periodic data (keyboards) | bounded polling interval |
| Isochronous | audio, video | reserved bandwidth, no retry |

An **endpoint** is a one-direction data source or sink inside a device; IN and OUT are named from the host's point of view. Maximum packet size at full speed is 64 bytes for bulk and interrupt, 1023 for isochronous.

## Enumeration

Attach, bus reset, read device descriptor, assign address, read configuration, interface and endpoint descriptors, set configuration.

## For firmware

The class CDC ACM (Communications Device Class, Abstract Control Model) makes a device appear as a serial port with standard operating-system drivers. Its "baud rate" setting is only information unless the device bridges to a real [[uart|UART]]. The STM32F446 has USB on-the-go controllers (OTG_FS and OTG_HS, RM0390).

## Power

A USB 2.0 device may draw 100 mA before configuration and up to 500 mA if its configuration requests it. A USB-C receptacle acting as a power consumer needs a 5.1 kΩ resistor to ground on each of CC1 and CC2.

## Pitfalls

- USB clock not accurate 48 MHz (full speed tolerates ±0.25 %): enumeration fails or is flaky.
- A charge-only cable with no data wires.
- Not servicing the stack often enough, so the host gives up.
- Forgetting a zero-length packet when a bulk transfer ends on an exact multiple of the packet size and the receiver does not know the length.
- Blocking forever on transmit when no program on the host is reading the port.

## Related

- [[uart]]
- [[clock-trees-and-plls]]
- [[esd-protection]]
- [[udev-rules]]
- [[bootloaders]]
