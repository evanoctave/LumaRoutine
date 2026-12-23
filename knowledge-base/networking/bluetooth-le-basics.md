---
id: kb-bluetooth-le-basics
title: "Bluetooth Low Energy basics"
type: note
domain: networking
tags: [networking, wireless, ble]
difficulty: 3
status: draft
prerequisites: []
next: [kb-lora-and-lpwan]
verified: false
updated: 2026-12-23
aliases: [BLE, Bluetooth LE]
sources: [tb-4-27-wireless-and-embedded-networking]
---

# Bluetooth Low Energy basics

Bluetooth Low Energy (BLE) is a short-range 2.4 GHz radio protocol for devices that exchange small amounts of data and sleep most of the time. It is a different protocol from Bluetooth Classic (the one used for classic audio streaming), although many chips support both. A peripheral **advertises**, a central (usually a phone) **scans and connects**, and data is then read and written as named attributes.

## Two layers you program against

| Layer | Defines |
|---|---|
| GAP (Generic Access Profile) | Roles (broadcaster, observer, peripheral, central), advertising, connecting |
| GATT (Generic Attribute Profile) | Services containing characteristics containing descriptors; runs over ATT (Attribute Protocol) |

```text
Service: Battery Service (UUID 0x180F)
  Characteristic: Battery Level (UUID 0x2A19)   read, notify
    Descriptor: CCCD (UUID 0x2902)              client writes it to enable notify
```

The GATT **server** holds the data (usually the peripheral) and the **client** asks for it. 16-bit UUIDs (universally unique identifiers) are assigned by the Bluetooth SIG; your own services use random 128-bit UUIDs.

| Server-to-client push | Confirmed by client |
|---|---|
| Notification | no |
| Indication | yes, one outstanding at a time |

## Numbers that shape a design

| Parameter | Value |
|---|---|
| Radio channels | 40, spaced 2 MHz; 37, 38, 39 are the primary advertising channels |
| Legacy advertising data | up to 31 bytes |
| Default ATT MTU (maximum transmission unit) | 23 bytes, leaving 20 bytes of notification payload |
| Connection interval | 7.5 ms to 4 s, in steps of 1.25 ms |

A larger MTU can be negotiated. Short intervals give low latency and throughput; long intervals save energy ([[power-budgeting]]). The central has the final say on the interval.

## Pitfalls

- Sending more than MTU minus 3 bytes in one notification. Negotiate the MTU or split the data, with sequence numbers ([[packet-framing-strategies]]).
- Notifying before the client has enabled it in the CCCD (Client Characteristic Configuration Descriptor).
- Forgetting that the peripheral must restart advertising after a disconnect (on many stacks, including ESP-IDF, this is your code's job).
- Assuming "Just Works" pairing protects against a man in the middle. It encrypts but does not authenticate the other side.
- Sending raw C structs: padding and byte order differ between ends ([[serialization-and-byte-order]]).
- Blocking inside stack callbacks; hand work to a task ([[queues-and-message-passing]]).
- Phones cache the GATT table of bonded devices, so changed services may not appear until the phone forgets the device.

## Related

[[wifi-basics]] · [[lora-and-lpwan]] · [[low-power-modes]] · [[serialization-and-byte-order]] · [[protocol-state-machines]] · [[threat-modeling]] · [[moc-networking]]
