---
id: kb-cobs-framing
title: "COBS framing"
type: note
domain: embedded
tags: [cobs, framing, serial]
difficulty: 3
status: draft
prerequisites: [kb-packet-framing-strategies]
next: []
verified: false
updated: 2026-12-23
aliases: [Consistent Overhead Byte Stuffing]
sources: [tb-4-10-uart]
---

# COBS framing

Consistent Overhead Byte Stuffing (COBS) rewrites a packet so that it contains no zero bytes, which frees 0x00 to be an unambiguous frame delimiter. A receiver that loses synchronisation discards bytes up to the next zero and is aligned again. Unlike escaping, the overhead is bounded and small.

## Encoding rule

The data is cut at each zero. Every block is prefixed by a code byte equal to (number of non-zero bytes in the block) + 1; the zero itself is not sent. Code 0xFF is special: 254 non-zero bytes follow and no zero is implied.

| Data (hex) | Encoded, with delimiter |
|---|---|
| `00` | `01 01 00` |
| `11 22 00 33` | `03 11 22 02 33 00` |
| `11 00 00 00` | `02 11 01 01 01 00` |

For $n \ge 1$ data bytes the encoding adds at most $\lceil n/254 \rceil$ bytes, plus one delimiter.

## Encoder

```c
#include <stddef.h>
#include <stdint.h>

/* out needs n + n/254 + 1 bytes; the caller appends the 0x00 delimiter. */
size_t cobs_encode(const uint8_t *in, size_t n, uint8_t *out)
{
    size_t code_at = 0, w = 1;
    uint8_t code = 1;
    for (size_t r = 0; r < n; r++) {
        if (in[r] != 0) {
            out[w++] = in[r];
            code++;
        }
        if (in[r] == 0 || (code == 0xFF && r + 1 < n)) {
            out[code_at] = code;
            code_at = w++;
            code = 1;
        }
    }
    out[code_at] = code;
    return w;
}
```

Decoding reverses it: read a code byte, copy `code - 1` bytes, then emit a zero if the code was not 0xFF and more encoded data remains.

## Pitfalls

- A decoder that trusts the code byte reads or writes past the buffer. Check every count against the remaining input and output space, and reject a zero inside a frame.
- COBS only delimits. It does not detect corruption; put a [[crc]] inside the encoded packet.
- Encoding needs to look ahead up to 254 bytes, so it cannot stream byte by byte without a buffer. [[slip-framing]] can.
- An overlong or never-terminated frame must not overflow the receive buffer: drop it and wait for the next delimiter.
- Not sending a leading delimiter after an idle period can glue line noise onto the first packet. An extra 0x00 is cheap; receivers ignore empty frames.

## Related

- [[slip-framing]]
- [[packet-framing-strategies]]
- [[ring-buffer]]
- [[uart]]
