---
id: kb-serialization-and-byte-order
title: "Serialization and byte order"
type: note
domain: embedded
tags: [serialization, endianness, protocols]
difficulty: 2
status: draft
prerequisites: [kb-endianness, kb-struct-padding-and-alignment]
next: [kb-protocol-versioning]
verified: false
updated: 2026-12-23
aliases: [marshalling, wire format]
sources: [tb-1-05-structs-unions-layout-endianness, tb-6-12-socket-programming]
---

# Serialization and byte order

Serialization turns in-memory values into a defined sequence of bytes, and deserialization does the reverse. The wire format must fix every field's width, byte order, signedness and position, independent of any compiler or CPU. Byte order (endianness) is which byte of a multi-byte value comes first: big-endian sends the most significant byte first ("network byte order"), little-endian the least significant.

| Value 0x12345678 | byte 0 | byte 1 | byte 2 | byte 3 |
|---|---|---|---|---|
| Big-endian | 12 | 34 | 56 | 78 |
| Little-endian | 78 | 56 | 34 | 12 |

## Portable field access

Shifts act on values, so this code is correct on any host and has no alignment requirement.

```c
#include <stdint.h>

void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0]
         | (uint32_t)p[1] << 8
         | (uint32_t)p[2] << 16
         | (uint32_t)p[3] << 24;
}
```

For a `float`, copy its bits into a `uint32_t` with `memcpy` and serialise that; both ends must use the IEEE 754 format.

On POSIX hosts `htons`, `htonl`, `ntohs` and `ntohl` convert between host and network order.

## Choosing a format

| Format | Use when |
|---|---|
| Hand-defined binary | small, fixed messages on a microcontroller |
| CBOR (RFC 8949), Protocol Buffers | fields evolve and several languages consume them |
| JSON (RFC 8259) | debugging ease matters more than size |

## Pitfalls

- Sending a C struct with `memcpy` or a pointer cast. Padding, alignment, endianness, `enum` size and bit-field layout can all differ between builds. See [[bit-fields]].
- Casting a byte pointer to `uint32_t *`. That is undefined behaviour when misaligned or when it breaks [[strict-aliasing]].
- Writing `p[0] << 24` without the `uint32_t` cast: the byte is promoted to `int` and shifting into the sign bit is undefined, see [[integer-promotion]].
- Using `long` or `int` in a wire format. Use [[fixed-width-integers]].
- Reading past the received length, or trusting a string to be terminated.

## Related

- [[endianness]]
- [[struct-padding-and-alignment]]
- [[snippet-read-le-be-integers]]
- [[protocol-versioning]]
- [[packet-framing-strategies]]
