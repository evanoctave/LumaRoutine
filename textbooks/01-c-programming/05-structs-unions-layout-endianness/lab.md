---
id: tb-1-05-structs-unions-layout-endianness-lab
title: "Lab: an event log codec"
type: lab
domain: c
tags: [lab, serialization, endianness, tagged-union]
difficulty: 3
status: draft
prerequisites: [tb-1-05-structs-unions-layout-endianness]
next: []
verified: "starter fails and reference solution passes make test with gcc 13.3 and clang 18.1, solution also with SAN=1, on Linux x86-64; not run on macOS"
updated: 2026-12-22
---

# Lab: an event log codec

**Time:** 1 to 3 hours. **Hardware:** none. **Tools:** a C11 compiler and `make`.

## Scenario

A device appends events to a region of flash. After a reset, or on a host that reads a dump, software walks the region and reconstructs them. You write the codec. The region may end in erased flash, contain records written by newer firmware, or be damaged.

## Format (normative)

All multi-byte integers are **little-endian**. Records follow one another with no padding.

| Offset | Size | Field |
|---:|---:|---|
| 0 | 1 | marker `0xE7` |
| 1 | 1 | type |
| 2 | 1 | payload length L |
| 3 | 2 | sequence number |
| 5 | 4 | time in ms |
| 9 | L | payload |

| Type | L | Payload |
|---|---|---|
| 1 boot | exactly 5 | reset cause (u8), boot count (u32) |
| 2 temperature alarm | exactly 5 | sensor (u8), temperature (s16, 0.1 °C), limit (s16, 0.1 °C) |
| 3 note | 0 to 16 | text bytes, not terminated |

Any other type is *unknown*: well-formed if its L bytes are present, whatever L is, and skippable. A byte `0xFF` where a marker is expected means erased flash: the end of the log.

## Setup

```sh
cd lab
make test          # builds; fails
make clean
```

You edit `lab/evlog.c` and one struct in `lab/evlog.h`. Do not edit the test.

## Tasks and acceptance criteria

1. **Predict.** Before writing code, write down the offset of every member of `struct ev_index_entry` as given, and of your reordering. Check both with `offsetof` or `gdb -batch -ex 'ptype /o struct ev_index_entry'`.
2. **Shrink the index.** `sizeof(struct ev_index_entry)` is at most 12, using the same member types, without `packed` or bit-fields.
3. **`ev_encode`** produces exactly the bytes of the format. It writes nothing and returns 0 for an unknown type, an over-long note or insufficient capacity.
4. **`ev_decode`** returns the statuses documented in `evlog.h`. It never reads past `len`, writes `*out` only on success, and reports `used` as documented. For a known type, a wrong L is corruption even if the record is also cut short.
5. **`ev_scan`** indexes known records, skips unknown ones and stops at the end, at damage or at `max`.
6. No pointer casts to wider or struct types, no unions for byte access, no `memcpy` to or from a whole struct. The result must not depend on host byte order. The tests cannot check all of this: review your own code for it.

## Self-check

```sh
make test && make clean && make test SAN=1 && make clean && make test CC=clang
```

All three must report `PASSED`. If `cc` on your machine is clang, use `CC=gcc` for the third when you have it.

Then explain aloud, without notes: why each bounds comparison in your decoder cannot wrap around, and what `ev_scan` would do if a record could consume zero bytes.

## Troubleshooting

| Observation | Look at |
|---|---|
| Multi-byte values reversed | the specification's byte order; it differs from the chapter's worked example |
| AddressSanitizer: heap-buffer-overflow in `ev_decode` | a field read before its existence was checked |
| UBSan: left shift cannot be represented | promotion of a `uint8_t` before shifting |
| Negative temperatures come out near 65536 | converting the raw unsigned value to signed |
| "Untouched output" check fails | assigning into `*out` before all checks have passed |
| `-Wconversion` errors | integer promotion made the result `int`; cast after checking the range |

## Extensions

- Append a CRC to each record and add a status for a mismatch. Define what the scanner does after one. (Extend the test first.)
- Write a Python dumper with `struct.unpack_from` and compare its view of a log with yours.
- Write a libFuzzer harness for `ev_scan` and run it for ten minutes.
- Cross-compile `evlog.c` for `cortex-m0` and inspect the disassembly: find the byte accesses.
