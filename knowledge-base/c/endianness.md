---
id: kb-endianness
title: "Endianness"
type: note
domain: c
tags: [c, memory-layout, protocols]
difficulty: 2
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-bitwise-operations]
verified: false
updated: 2026-12-23
aliases: [byte order, big-endian, little-endian]
sources: [tb-1-05-structs-unions-layout-endianness, tb-3-01-computer-organization-and-data-representation]
---

# Endianness

Endianness is the order in which the bytes of a multi-byte value are stored at increasing addresses. Little-endian puts the least significant byte first; big-endian puts the most significant byte first. It matters only when bytes cross a boundary: network, file, bus, debugger memory view, or a pointer of a different width.

The value `0x11223344` stored at address A:

| Address | A | A+1 | A+2 | A+3 |
|---|---|---|---|---|
| little-endian | 44 | 33 | 22 | 11 |
| big-endian | 11 | 22 | 33 | 44 |

STM32, ESP32, x86-64 and Apple silicon run little-endian. Internet protocol headers use big-endian ("network byte order"); the POSIX functions `htons`, `htonl`, `ntohs`, `ntohl` in `<arpa/inet.h>` convert. Sensors and file formats choose either: read the datasheet.

Shifts operate on values, not memory, so this code is correct on any host:

```c
#include <assert.h>
#include <stdint.h>

static uint32_t get_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
           (uint32_t)p[2] << 8  | (uint32_t)p[3];
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

int main(void)
{
    const uint8_t in[4] = {0x11, 0x22, 0x33, 0x44};
    uint8_t out[2];
    assert(get_be32(in) == UINT32_C(0x11223344));
    put_le16(out, 0xBEEFu);
    assert(out[0] == 0xEF && out[1] == 0xBE);
    return 0;
}
```

## Pitfalls

- `memcpy` of a `uint16_t` into a transmit buffer: the wire order now depends on the CPU.
- Writing `p[0] << 24` without the `uint32_t` cast: [[integer-promotion]] makes it a signed shift, undefined for values of 128 and above.
- Swapping twice (once in the driver, once in the caller).
- Confusing byte order with bit order on a serial line: a universal asynchronous receiver-transmitter (UART) normally sends the least significant bit first, while I2C sends the most significant bit first.
- Assuming a 16-bit sensor register pair is big-endian because another part from the same vendor was.

## Related

- [[unions-and-type-punning]]
- [[bitwise-operations]]
- [[snippet-endianness-swap]]
- [[snippet-read-le-be-integers]]
- [[sheet-tcp-ip-headers-and-ports]]
