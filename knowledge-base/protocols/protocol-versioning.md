---
id: kb-protocol-versioning
title: "Protocol versioning"
type: note
domain: embedded
tags: [versioning, compatibility, protocol-design]
difficulty: 3
status: draft
prerequisites: [kb-serialization-and-byte-order]
next: []
verified: false
updated: 2026-12-23
aliases: [wire compatibility]
sources: [tb-4-16-ota-firmware-updates, tb-6-13-application-protocols-and-mqtt]
---

# Protocol versioning

Protocol versioning is the set of rules that lets two endpoints built at different times talk safely, or fail cleanly. Devices in the field are updated late or never, so assume old and new will meet. Backward compatibility means new code reads old messages; forward compatibility means old code tolerates new ones.

## Mechanisms

| Mechanism | Use |
|---|---|
| Version byte in the header | reject or branch on incompatible layouts |
| Major.minor | major breaks the format; minor only adds |
| Length field and append-only fields | old readers skip the tail they do not know |
| Type-length-value (TLV) | optional fields, each skippable |
| Capability bits | ask what the peer supports instead of guessing from a number |
| Handshake | exchange supported range, use the highest common version |

## Negotiation

Each side states a supported range. The chosen version is

$$v = \min(\text{max}_A, \text{max}_B), \quad \text{valid only if } v \ge \max(\text{min}_A, \text{min}_B)$$

```c
#include <stdint.h>

/* Returns the common version, or 0 if the ranges do not overlap. */
uint8_t negotiate(uint8_t a_min, uint8_t a_max, uint8_t b_min, uint8_t b_max)
{
    uint8_t hi = a_max < b_max ? a_max : b_max;
    uint8_t lo = a_min > b_min ? a_min : b_min;
    return hi >= lo ? hi : 0;
}
```

## Compatibility rules to write down

- Never reuse or renumber a message type, field tag or error code.
- A new field needs a defined meaning when absent.
- Say whether reserved bits are ignored or rejected. "Send zero, ignore on receive" permits later use.
- Unknown message type: reply "unsupported" rather than staying silent.
- Keep the version field, framing and CRC fixed forever, or nothing can be decoded well enough to report a mismatch.

## Pitfalls

- Adding a version field "later". It cannot be retrofitted cleanly.
- Requiring an exact length, which makes every appended field a breaking change.
- Changing units or meaning of a field without a new major version.
- An update that cannot speak to the bootloader or host tool needed to roll it back, see [[firmware-update-strategies]].
- Letting a peer downgrade to a version with a known security hole.
- Not testing new code against recorded messages from old releases.

## Related

- [[serialization-and-byte-order]]
- [[semantic-versioning]]
- [[bootloaders]]
- [[protocol-state-machines]]
