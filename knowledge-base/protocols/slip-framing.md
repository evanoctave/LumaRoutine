---
id: kb-slip-framing
title: "SLIP framing"
type: note
domain: embedded
tags: [slip, framing, serial]
difficulty: 2
status: draft
prerequisites: [kb-packet-framing-strategies]
next: [kb-cobs-framing]
verified: false
updated: 2026-12-23
aliases: [Serial Line Internet Protocol]
sources: [tb-4-10-uart]
---

# SLIP framing

Serial Line Internet Protocol (SLIP, RFC 1055) framing marks packet boundaries with a reserved END byte and escapes any END that appears in the data. It is tiny, streams one byte at a time with no lookahead, and its worst-case size is twice the data.

## Special bytes

| Name | Value | Meaning |
|---|---|---|
| END | 0xC0 | frame boundary |
| ESC | 0xDB | next byte is an escape code |
| ESC_END | 0xDC | `ESC ESC_END` stands for data byte 0xC0 |
| ESC_ESC | 0xDD | `ESC ESC_ESC` stands for data byte 0xDB |

Data `01 C0 DB 02` goes on the wire as `C0 01 DB DC DB DD 02 C0`. The leading END is optional and flushes any noise received while the line was idle.

## Sending

```c
#include <stddef.h>
#include <stdint.h>

typedef void (*put_fn)(uint8_t byte, void *ctx);

void slip_send(const uint8_t *p, size_t n, put_fn put, void *ctx)
{
    put(0xC0, ctx);
    for (size_t i = 0; i < n; i++) {
        if (p[i] == 0xC0)      { put(0xDB, ctx); put(0xDC, ctx); }
        else if (p[i] == 0xDB) { put(0xDB, ctx); put(0xDD, ctx); }
        else                   { put(p[i], ctx); }
    }
    put(0xC0, ctx);
}
```

The receiver is a three-state machine: normal, escape seen, and discarding (after an overflow or a bad escape, until the next END).

## SLIP or COBS

| | SLIP | [[cobs-framing]] |
|---|---|---|
| Worst-case size for $n$ data bytes | $2n+2$ | $n + \lceil n/254 \rceil + 1$ |
| Encoder lookahead | none | up to 254 bytes |
| Buffer sizing | depends on content | nearly constant overhead |

## Pitfalls

- Sizing the transmit buffer for the average case. Payloads full of 0xC0 double.
- Sizing a timeout or a bus schedule from the unescaped length.
- Delivering empty frames produced by back-to-back END bytes. Ignore them.
- Expecting integrity or addressing: SLIP has neither, no length, no type and no [[crc]]. Add them inside the frame.
- Computing the CRC over escaped bytes on one side and raw bytes on the other. Compute it on the raw data, then escape data and CRC together.

## Related

- [[cobs-framing]]
- [[packet-framing-strategies]]
- [[protocol-state-machines]]
- [[uart]]
