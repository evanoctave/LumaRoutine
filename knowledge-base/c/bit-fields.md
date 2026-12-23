---
id: kb-bit-fields
title: "Bit-fields"
type: note
domain: c
tags: [c, structs, registers]
difficulty: 3
status: draft
prerequisites: [kb-struct-padding-and-alignment]
next: [kb-bitwise-operations]
verified: false
updated: 2026-12-23
aliases: [bitfields]
sources: [tb-1-05-structs-unions-layout-endianness, tb-1-06-bit-manipulation]
---

# Bit-fields

A bit-field is a struct member declared with a width in bits. It saves space and gives names to sub-byte values, but **where the bits land is implementation-defined**: allocation order within a storage unit, whether a field may straddle units, and the unit's alignment all come from the compiler's ABI. Use them for in-memory flags; use explicit masks and shifts for anything another system reads.

| Declaration | Meaning |
|---|---|
| `unsigned mode : 2;` | values 0 to 3 |
| `signed flag : 1;` | values 0 and -1 |
| `int x : 3;` | signedness implementation-defined: avoid |
| `unsigned : 4;` | 4 unnamed padding bits |
| `unsigned : 0;` | next field starts in a new unit |

```c
#include <assert.h>

struct status {
    unsigned ready : 1;
    unsigned mode  : 2;
    unsigned count : 5;
};

int main(void)
{
    struct status s = {0};
    s.mode = 3u;
    s.mode++;               /* unsigned field wraps modulo 4 */
    assert(s.mode == 0u);
    assert(s.ready == 0u && s.count == 0u);
    return 0;
}
```

The portable equivalent of writing `mode` into a register image is `reg = (reg & ~(0x3u << 1)) | (mode << 1);`, where the position is stated in the code. STM32 CMSIS headers take this route with `_Pos` and `_Msk` macros and do not use bit-fields for registers.

## Pitfalls

- Overlaying a bit-field struct on a hardware register or protocol header. It may match today's compiler and break on another, or on a big-endian target.
- Writing one field is a read-modify-write of the whole storage unit. On registers with write-1-to-clear flags this clears flags you did not mean to touch ([[critical-sections]]).
- Adjacent bit-fields are one *memory location*: two threads, or a thread and an interrupt, updating neighbouring fields race with each other.
- `&s.mode` and `sizeof s.mode` are not allowed.
- A field of type `uint8_t` or an enum is an implementation-defined extension.

## Related

- [[bitwise-operations]]
- [[struct-padding-and-alignment]]
- [[memory-mapped-io]]
- [[critical-sections]]
- [[snippet-bit-field-extract-insert]]
