---
id: kb-crc
title: "Cyclic redundancy check (CRC)"
type: note
domain: embedded
tags: [crc, error-detection, protocols]
difficulty: 3
status: draft
prerequisites: [kb-bitwise-operations]
next: [kb-checksums-vs-crcs]
verified: false
updated: 2026-12-23
aliases: [CRC]
sources: [tb-1-06-bit-manipulation, tb-4-10-uart, tb-4-13-can-bus]
---

# Cyclic redundancy check (CRC)

A cyclic redundancy check (CRC) is the remainder left after dividing the message, read as a polynomial with coefficients in GF(2) (arithmetic where add and subtract are both XOR), by a fixed generator polynomial. The sender appends the remainder; the receiver recomputes it and rejects the frame on mismatch. It detects accidental corruption. It does not correct it and gives no protection against a deliberate attacker.

$$R(x) = \left( M(x)\cdot x^{n} \right) \bmod G(x)$$

## Parameters that define a CRC

A name such as "CRC-16" is not enough. Both ends must agree on width, polynomial, initial value, input reflection, output reflection, final XOR, and byte order on the wire.

| Variant | Poly | Init | Reflected | XorOut | Check of ASCII `123456789` |
|---|---|---|---|---|---|
| CRC-8/SMBUS | 0x07 | 0x00 | no | 0x00 | 0xF4 |
| CRC-16/IBM-3740 ("CCITT-FALSE") | 0x1021 | 0xFFFF | no | 0x0000 | 0x29B1 |
| CRC-16/XMODEM | 0x1021 | 0x0000 | no | 0x0000 | 0x31C3 |
| CRC-16/MODBUS | 0x8005 | 0xFFFF | yes | 0x0000 | 0x4B37 |
| CRC-32/ISO-HDLC (Ethernet, zlib) | 0x04C11DB7 | 0xFFFFFFFF | yes | 0xFFFFFFFF | 0xCBF43926 |

## Bitwise form (CRC-16/IBM-3740)

```c
#include <stddef.h>
#include <stdint.h>

uint16_t crc16_ibm3740(const uint8_t *p, size_t n)
{
    uint16_t crc = 0xFFFFu;
    while (n--) {
        crc ^= (uint16_t)((uint16_t)*p++ << 8);
        for (int i = 0; i < 8; i++) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}
```

A 256-entry lookup table processes one byte per step instead of one bit, trading flash for speed. Many microcontrollers have a CRC peripheral; check its polynomial, width and reflection options in the part's reference manual before assuming it matches.

## What an n-bit CRC detects

- All single-bit errors.
- All burst errors spanning at most $n$ bits.
- All odd numbers of flipped bits, only if $G(x)$ has the factor $(x+1)$. 0x1021 and 0x8005 do; the CRC-32 polynomial does not.
- Longer random corruption slips through with probability about $2^{-n}$.

Detection of 2- and 3-bit errors depends on the polynomial and the message length, so long frames weaken the guarantee.

## Pitfalls

- Matching the polynomial but not init, reflection or final XOR. Always test against the check value.
- Sending the CRC in the wrong byte order: [[modbus]] sends the low byte first.
- Not covering the length field, so a corrupted length goes unnoticed until the receiver has read the wrong number of bytes.
- Treating a CRC as authentication. Use a message authentication code, see [[hashing-and-macs]].

## Related

- [[checksums-vs-crcs]]
- [[packet-framing-strategies]]
- [[sheet-crc-parameters]]
- [[snippet-crc8-bitwise]]
- [[can-frame-format]]
