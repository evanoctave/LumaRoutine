---
id: kb-checksums-vs-crcs
title: "Checksums versus CRCs"
type: note
domain: embedded
tags: [checksum, crc, error-detection]
difficulty: 2
status: draft
prerequisites: [kb-crc]
next: []
verified: false
updated: 2026-12-23
aliases: [checksum comparison]
sources: [tb-4-10-uart, tb-6-11-tcp-ip-networking]
---

# Checksums versus CRCs

A checksum is a check value made by adding the message's bytes or words. A cyclic redundancy check (CRC) is made by polynomial division. Both detect accidental corruption; a checksum is cheaper in software, a CRC catches far more error patterns for the same number of check bits. Default to a CRC for a new link unless measurement says you cannot afford it.

| Method | How | Misses | Typical use |
|---|---|---|---|
| Parity bit | XOR of bits | any even number of flips | [[uart]] frames |
| XOR byte | XOR of bytes | same bit flipped in two bytes; any reordering | simple sensor protocols |
| Additive sum mod 256 | add bytes | reordering, inserted zeros, compensating changes | Intel HEX (stores the two's complement) |
| Internet checksum | 16-bit ones' complement sum | reordering of 16-bit words | IP, TCP, UDP (RFC 1071) |
| Fletcher-16 | two running sums mod 255 | cannot tell 0x00 from 0xFF bytes | low-cost, order-sensitive check |
| CRC-16 / CRC-32 | polynomial remainder | about $2^{-16}$ / $2^{-32}$ of random corruption | links, storage, firmware images |
| Cryptographic MAC | keyed hash | forgery needs the key | tamper protection |

## Why order matters

```c
#include <stddef.h>
#include <stdint.h>

uint8_t sum8(const uint8_t *p, size_t n)
{
    uint8_t s = 0;
    while (n--) s = (uint8_t)(s + *p++);
    return s;               /* {1,2} and {2,1} give the same value */
}

uint16_t fletcher16(const uint8_t *p, size_t n)
{
    uint16_t a = 0, b = 0;
    while (n--) {
        a = (uint16_t)((a + *p++) % 255u);
        b = (uint16_t)((b + a) % 255u);   /* weights bytes by position */
    }
    return (uint16_t)((b << 8) | a);
}
```

Fletcher-16 of the ASCII string `abcde` is 0xC8F0.

## Pitfalls

- An all-zero buffer with a zero-initialised checksum or CRC verifies as valid. A stuck-low line or erased record then passes. Use a non-zero initial value or final XOR, and check a magic number or length too.
- Erased flash reads as 0xFF. Make sure an all-0xFF record cannot pass, see [[nonvolatile-storage]].
- Assuming the TCP or Ethernet check protects your data end to end. It does not cover bugs in your own buffers, or storage after reception.
- Using either as a security control. Anyone who changes the data can recompute it.

## Related

- [[crc]]
- [[snippet-fletcher16]]
- [[packet-framing-strategies]]
- [[hashing-and-macs]]
- [[tcp]]
