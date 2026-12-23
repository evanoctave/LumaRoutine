---
id: kb-packet-framing-strategies
title: "Packet framing strategies"
type: note
domain: embedded
tags: [framing, protocol-design, serial]
difficulty: 2
status: draft
prerequisites: [kb-uart]
next: [kb-cobs-framing, kb-slip-framing, kb-crc]
verified: false
updated: 2026-12-23
aliases: [message framing]
sources: [tb-4-10-uart, tb-6-12-socket-programming]
---

# Packet framing strategies

Framing is how a receiver finds where each message starts and ends in a byte stream. A [[uart]] link and a [[tcp]] connection deliver bytes, not messages: one read may return half a message or three and a half. Every protocol on a stream needs a framing rule and a way to recover after corruption.

## Options

| Strategy | Boundary found by | Good | Bad |
|---|---|---|---|
| Fixed length | counting | trivial | one lost byte shifts everything; wasteful |
| Delimiter in text | newline or similar | human readable | payload may not contain it |
| Byte stuffing | reserved byte, data escaped or recoded | reliable resynchronisation | encode step; [[slip-framing]], [[cobs-framing]] |
| Sync word + length + CRC | marker, then count | any payload, no recoding | marker can occur in data; a bad length stalls the receiver |
| Timing gap | line silence | no overhead | needs precise timing; [[modbus]] RTU |
| Hardware framing | the bus itself | no software | only on buses that have it: [[can-bus]], Ethernet, [[udp]] datagrams |

A common good default for a new serial link: header (version, type, sequence number), payload, [[crc]], all COBS encoded, then a 0x00 delimiter.

```
 |<------------- COBS encoded ------------->|
 [ ver | type | seq | payload ... | CRC-16 ] 0x00
```

## Design checklist

- State a maximum frame size and reject anything longer before storing it.
- Define what the CRC covers and its exact parameters.
- Define byte order for every multi-byte field, see [[serialization-and-byte-order]].
- Say what happens after an error: what is discarded and where scanning resumes.
- Add a partial-frame timeout so a truncated message cannot block the next one.
- Count CRC failures, overruns and timeouts so link quality is visible.

## Pitfalls

- Assuming one `recv()` or one idle-line interrupt equals one message.
- Trusting a received length field as a copy size. Check it against the buffer first, see [[input-validation]].
- With sync plus length, discarding everything claimed by a corrupt length. Resume the search just after the false sync byte, which means keeping the bytes until the CRC passes.
- Testing only with clean data. Feed the receiver random bytes, truncated frames and doubled frames on the host, see [[firmware-testing-strategies]].

## Related

- [[cobs-framing]]
- [[slip-framing]]
- [[crc]]
- [[protocol-state-machines]]
- [[protocol-versioning]]
- [[ring-buffer]]
