---
id: lib-c-serialize
title: eos_serialize - endian-explicit, bounds-checked binary encoding
type: doc
domain: embedded
tags: [library, serialization, endianness, tlv, varint, protocols]
verified: "make test, make SAN=1 test, make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; compiled for Cortex-M4 (arm-none-eabi-gcc 13.2), not run on hardware"
updated: 2026-12-23
---

# eos_serialize - turn values into bytes and back, safely

## What it is / is not

Byte-order-explicit load/store functions, a bounds-checked writer and reader over your buffer,
LEB128 and zigzag varints, and a small TLV format. No allocation.

It is **not** a schema language or a protocol: no framing, resynchronisation, checksums (see
`../crc/`) or versioning rules.

## Quick start

```c
#include "eos/serialize.h"

uint8_t buf[32];
eos_serialize_writer_t w;
eos_serialize_writer_init(&w, buf, sizeof buf);
eos_serialize_put_u16_be(&w, 0xCAFE);
eos_serialize_put_svarint(&w, -42);
eos_serialize_put_blob(&w, "hi", 2);
if (eos_serialize_writer_status(&w) != EOS_OK) { /* one check for the whole message */ }

eos_serialize_reader_t r;
uint16_t magic; int64_t delta; const uint8_t *s; size_t n;
eos_serialize_reader_init(&r, buf, eos_serialize_writer_length(&w));
eos_serialize_get_u16_be(&r, &magic);
eos_serialize_get_svarint(&r, &delta);
eos_serialize_get_blob(&r, &s, &n);
if (eos_serialize_reader_status(&r) != EOS_OK) { /* reject; values are zero, not garbage */ }
```

A runnable TLV encoder/decoder is in `examples/sensor_packet.c`.

## Why you never cast a struct onto a wire buffer

```c
struct msg { uint8_t type; uint32_t value; };
const struct msg *m = (const struct msg *)rx_buffer;   /* do not do this */
```

1. **Padding.** The compiler may insert bytes between members: here `sizeof` is typically 8, not
   5, and `value` is read from offset 4.
2. **Alignment.** `rx_buffer + 1` need not be a multiple of 4. A misaligned access is undefined
   behaviour in C. Some cores fault on it (Cortex-M0 does; Cortex-M3/M4 fault for multi-word
   instructions such as `LDRD`, or for any access when `UNALIGN_TRP` is set), so it may work
   until a compiler upgrade picks a different instruction.
3. **Byte order.** The wire has one order; the CPU has its own. The cast silently uses the CPU's.
4. **Aliasing.** Reading a `uint8_t` array through a `struct msg *` breaks the effective-type
   rule, so the optimiser may assume the two never refer to the same memory.
5. **Trust.** Nothing checks that enough bytes actually arrived.

`__attribute__((packed))` deals with padding and makes the compiler emit safe member accesses, but
is non-standard, leaves byte order and length checking to you, and a pointer taken to a packed
member is misaligned again. Shifts and masks solve 1-4 portably and the cursor solves 5.
Compilers often turn them into a single load (plus a byte swap) where the target allows it.

## Wire formats

* **Fixed width:** `_le` puts the least-significant byte first, `_be` the most significant.
  Signed values are two's complement. Floats are their IEEE-754 bits in the chosen order.
* **uvarint (LEB128):** 7 bits per byte, low group first; the top bit means "more follows".
  300 is `AC 02`. 1 to 10 bytes. The decoder rejects non-minimal forms such as `80 00`, so each
  value has one encoding (some other decoders accept them).
* **svarint:** zigzag first (0, -1, 1, -2 become 0, 1, 2, 3) so small negatives stay short.
* **blob:** uvarint length, then that many bytes.
* **TLV:** type (1 byte), length (2 bytes, big-endian), value. A receiver can skip types it does
  not know, which is how a format grows without breaking old readers.

## API summary

All names begin `eos_serialize_`. Every operation is ISR-safe on a cursor nobody else is using.

| Functions | Purpose | Complexity |
|---|---|---|
| `load_le16/32/64`, `load_be*`, `store_le*`, `store_be*` | unchecked, any alignment | O(1) |
| `writer_init`, `writer_status/pos/length/remaining` | set up and inspect | O(1) |
| `writer_seek`, `writer_skip` | back-patch a field; reserve zeroed space | O(1), O(n) |
| `put_u8/u16/u32/u64`, `put_i*`, `put_f32/f64` (`_le`/`_be`) | checked writes | O(1) |
| `put_bytes`, `put_blob` | raw and length-prefixed data | O(n) |
| `put_uvarint`, `put_svarint`, `zigzag_encode/decode` | varints | O(1) |
| `reader_init`, `reader_status/pos/remaining/seek/skip` | set up and move | O(1) |
| `get_*` fixed width, `get_uvarint`, `get_svarint` | checked reads | O(1) |
| `get_bytes`, `get_view`, `get_blob` | copy, or borrow without copying | O(n), O(1), O(1) |
| `tlv_put`, `tlv_next` | write a record; iterate records | O(n), O(1) |

| Error | Meaning |
|---|---|
| `EOS_ERR_FULL` | does not fit in the writer |
| `EOS_ERR_EMPTY` | input ends early (truncated) |
| `EOS_ERR_RANGE` | seek outside the message |
| `EOS_ERR_OVERFLOW` | varint over 64 bits, or TLV value over 65535 bytes |
| `EOS_ERR_FORMAT` | non-minimal varint |
| `EOS_ERR_ARG` | NULL pointer |
| `EOS_ERR_NOT_FOUND` | `tlv_next` reached a clean end (not an error state) |

## Design rationale

* **Sticky errors** keep encode/decode code linear; checking thirty calls individually is the
  kind of code where one check gets forgotten. Failed operations are all-or-nothing, and failed
  reads produce zero. Still check the status before *acting* on any value.
* **No out-of-bounds arithmetic:** tests are `n > cap - pos`, never `pos + n > cap`, which wraps.
* **Lengths from the wire are untrusted:** `get_blob` compares as `uint64_t` before narrowing to
  `size_t`, which matters on 32-bit targets.
* **Writer length is separate from position**, so seeking back to patch a header does not
  shorten the message.
* **Rejected:** struct overlays (above); a format-string API like Python's `struct` (not type
  checked); returning values instead of status (no way to tell 0 from failure); a growing
  buffer (needs a heap).
* Fixed-width TLV type and length are simple to parse and to read in a hex dump; varint types
  would save a byte at the cost of that.

## Memory and performance

RAM: writer 20 bytes, reader 16 bytes on Cortex-M4 (measured with `arm-none-eabi-nm`); both can
live on the stack. No static data.

Code size of `serialize.o`, all functions: **2154 bytes** `.text` for Cortex-M4 at `-Os` (5658 on
x86-64 with gcc 13.3 `-Os`, per `size`). Its only external symbols are `memcpy` and `memset`.

```
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/serialize.c -o <tmp>.o && arm-none-eabi-size <tmp>.o
```

Speed was not measured. Compile with `-ffunction-sections` and link with `-Wl,--gc-sections` to
drop unused functions.

## Concurrency and interrupt safety

No global state. A cursor has no locking: one user at a time. Do not change a buffer while a
reader is decoding it (for example, a DMA still filling it); views from `get_view`, `get_blob`
and `tlv_next` point into that buffer and live only as long as it does.

## Limitations

* `float`/`double` must be IEEE-754 binary32/64 (checked at compile time) and stored in the same
  byte order as integers. That holds on x86-64, AArch64 and Cortex-M as normally configured.
* Requires the optional exact-width types (`uint8_t` ... `uint64_t`), so no 16-bit-`char` DSPs.
* No bit-packed fields, no half floats, no streaming across multiple buffers.

## Verification

Run on Linux x86-64, 2026-12-23: `make test` (gcc 13.3), `make SAN=1 test`, `make CC=clang test`
(clang 18.1) and a `-DCMAKE_BUILD_TYPE=Release` build with both compilers: all passed
(14 tests, including hand-written byte vectors, truncation tests and 2000 seeded random
round-trips). `examples/sensor_packet.c` was run. The headers also compile as C++20 with g++.
**Not run on hardware or on a big-endian machine** (the code never depends on host integer order,
but that has not been executed). ThreadSanitizer not run (no threads).

## Related

Textbook: `tb-1-12-defensive-c-and-coding-standards`. Libraries: `../crc/`, `../common/`.

## Licence

MIT - see the repository `LICENSE`.
