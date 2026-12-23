---
id: kb-struct-padding-and-alignment
title: "Struct padding and alignment"
type: note
domain: c
tags: [c, structs, memory-layout]
difficulty: 2
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-bit-fields]
verified: false
updated: 2026-12-23
aliases: [padding, alignment, offsetof]
sources: [tb-1-05-structs-unions-layout-endianness]
---

# Struct padding and alignment

Alignment is the requirement that an object's address be a multiple of some power of two. Padding is the unnamed bytes a compiler inserts in a struct so each member is aligned, plus tail padding so that arrays of the struct stay aligned. Members are never reordered; the first is at offset 0; the struct's alignment is that of its strictest member.

On 32-bit Arm and on 64-bit Linux/macOS:

```
struct bad  { char a; int b; char c; };   12 bytes   a . . . b b b b c . . .
struct good { int b; char a; char c; };    8 bytes   b b b b a c . .
```

```c
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

struct bad  { char a; int32_t b; char c; };
struct good { int32_t b; char a; char c; };

static_assert(sizeof(struct bad) == 12, "layout");
static_assert(sizeof(struct good) == 8, "layout");
static_assert(offsetof(struct bad, b) == 4, "layout");
static_assert(_Alignof(struct bad) == _Alignof(int32_t), "layout");

int main(void)
{
    return 0;
}
```

To remove padding, GCC and Clang offer `__attribute__((packed))` (non-standard). Members may then be misaligned: the compiler emits safe code for `s.member`, but a plain pointer to such a member loses that knowledge. To force stronger alignment, use `_Alignas` (for example on a buffer used by direct memory access, DMA).

A Cortex-M4 handles many unaligned single loads and stores to normal memory in hardware, at extra cost, but multi-word instructions such as `LDM` and `LDRD` fault, and Cortex-M0 faults on any unaligned access.

## Pitfalls

- Sending `sizeof(struct)` bytes on a wire or to flash and expecting another compiler to agree. Serialize field by field.
- `memcmp` of two structs: padding bytes hold indeterminate values.
- Copying a struct to another privilege level or onto a link leaks whatever was in the padding; `memset` it first.
- Taking `&packed.member` (GCC warns with `-Waddress-of-packed-member`).
- Assuming `uint64_t` aligns the same everywhere: 8 bytes in the 32-bit Arm ABI, 4 inside structs on 32-bit x86.

## Related

- [[bit-fields]]
- [[unions-and-type-punning]]
- [[endianness]]
- [[flexible-array-members]]
- [[memory-mapped-io]]
- [[snippet-container-of]]
