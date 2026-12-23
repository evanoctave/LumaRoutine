---
id: kb-can-frame-format
title: "CAN frame format"
type: note
domain: embedded
tags: [can, framing]
difficulty: 3
status: draft
prerequisites: [can-bus]
next: [can-error-handling]
verified: false
updated: 2026-12-23
aliases: [CAN data frame, bit stuffing]
sources: [tb-4-13-can-bus]
---

# CAN frame format

A CAN (Controller Area Network) frame is the unit the controller sends: identifier, control bits, 0 to 8 data bytes (classic CAN), a 15-bit cyclic redundancy check (CRC), an acknowledge slot and an end marker.

## Standard (11-bit identifier) data frame

| Field | Bits | Notes |
|---|---|---|
| SOF (start of frame) | 1 | dominant |
| Identifier | 11 | MSB first, used in arbitration |
| RTR (remote transmission request) | 1 | 0 data, 1 remote frame |
| IDE (identifier extension) | 1 | 0 standard |
| r0 reserved | 1 | |
| DLC (data length code) | 4 | |
| Data | 0 to 64 | |
| CRC + delimiter | 15 + 1 | |
| ACK slot + delimiter | 1 + 1 | any receiver drives the slot dominant |
| EOF (end of frame) | 7 | recessive |
| Interframe space | 3 | recessive |

An extended (29-bit) frame sends 11 identifier bits, SRR and IDE (both recessive), 18 more identifier bits, then RTR, r1, r0 and DLC. A standard data frame beats an extended one with the same first 11 bits.

## Bit stuffing

From SOF through the CRC sequence, after five equal bits the transmitter inserts one opposite bit, which receivers remove. This guarantees edges for resynchronisation.

## Worst-case length, 8 data bytes, including interframe space

| Identifier | No stuffing | Worst case | At 500 kbit/s |
|---|---|---|---|
| 11-bit | 111 bits | 135 bits | 270 µs |
| 29-bit | 131 bits | 160 bits | 320 µs |

For a stuffable region of $n$ bits the worst number of stuff bits is $\lfloor (n-1)/4 \rfloor$ ($n$ = 98 standard, 118 extended). Use these figures for bus load: $\text{load} = \sum \text{bits}_i \times \text{rate}_i / \text{bit rate}$.

## Pitfalls

- Estimating bus load from data bytes only: overhead exceeds the payload.
- Casting a C struct into the 8 data bytes. Layout and [[endianness]] differ between nodes; serialise explicitly ([[serialization-and-byte-order]]).
- Assuming ACK means the intended receiver got and processed the message. It only means some node received a frame without a CRC error.
- Ignoring the DLC and reading 8 bytes.

## Related

- [[can-bus]]
- [[can-error-handling]]
- [[crc]]
- [[serialization-and-byte-order]]
- [[deadline-and-jitter]]
