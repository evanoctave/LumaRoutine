---
id: tb-1-05-structs-unions-layout-endianness
title: Structs, unions, layout and endianness
type: chapter
domain: c
tags: [structs, unions, alignment, padding, packed, bit-fields, endianness, serialization, opaque-types]
difficulty: 3
status: draft
prerequisites: [tb-1-02-pointers-arrays-strings, tb-1-03-memory-model-stack-heap-static]
next: [tb-1-06-bit-manipulation]
verified: "examples, exercise solutions and lab solution built and run with gcc 13.3 and clang 18.1 (-std=c11 -Werror), also under ASan/UBSan, on Linux x86-64; lab skeleton confirmed to fail; 32-bit layout assertions compiled with arm-none-eabi-gcc 13.2; unaligned-access demo run in QEMU 8.2 (-M microbit, -M mps2-an385); not run on macOS, a big-endian machine or physical hardware"
updated: 2026-12-22
---

# 1.05 — Structs, unions, layout and endianness

> **Why this matters**
> Every packet, flash record, peripheral register block and inter-processor message is a sequence of bytes with an agreed meaning. A C `struct` looks like that agreement but is not one: the compiler chooses padding, the CPU chooses byte order, and the processor may refuse to load a word from an odd address. Firmware that ignores this works on your laptop and then corrupts data, or hard-faults, on the target.

## Learning objectives

After this chapter you can:

- compute the offset of every member, the size and the alignment of a struct by hand, then prove your answer with `offsetof`, `sizeof`, `_Alignof` and `_Static_assert`;
- reorder members to remove padding and say when the saving is worth it;
- explain what `__attribute__((packed))` changes, predict which unaligned accesses fault on Cortex-M0 and Cortex-M4, and avoid creating misaligned pointers;
- state which properties of bit-fields are implementation-defined and why that rules them out for wire formats;
- build a tagged union, and pun types in a way that is valid C;
- encode and decode multi-byte values with shifts so that the code is independent of host byte order and buffer alignment;
- design a versioned binary record and write a decoder that never reads out of bounds;
- use flexible array members, designated initializers, compound literals and opaque types correctly.

## Prerequisites and where this leads

You need pointers, pointer arithmetic and `void *` from [1.02 Pointers, arrays and strings](../02-pointers-arrays-strings/README.md), and storage duration and object lifetime from [1.03 The memory model](../03-memory-model-stack-heap-static/README.md). The flexible-array example uses `malloc`, covered in [1.04 Dynamic memory management](../04-dynamic-memory-management/README.md).

Next is [1.06 Bit manipulation](../06-bit-manipulation/README.md), which develops the masks and shifts used here. Related rules are treated fully in [1.07 Undefined behavior and the integer rules](../07-undefined-behavior-and-integer-rules/README.md) and [1.08 The preprocessor, linkage and qualifiers](../08-preprocessor-linkage-and-qualifiers/README.md) (`volatile` is essential for register structs). The hardware side of alignment belongs to [3.02 Arm Cortex-M architecture](../../03-machine-level/02-arm-cortex-m-architecture/README.md).

## 1. Objects, bytes and alignment

C describes memory as a sequence of bytes. Every object occupies a contiguous run of them, and `sizeof` tells you how long the run is. The content of those bytes, viewed as `unsigned char`, is the object's **representation**. You may always inspect any object through an `unsigned char *`; that permission is the foundation of everything portable in this chapter.

An object type also has an **alignment**: an integer, always a power of two, that the object's address must be a multiple of. `_Alignof(uint32_t)` is 4 on every platform in this book, so a `uint32_t` object lives at an address ending in binary `00`.

The reason is in the hardware. A 32-bit processor's data bus moves 32 bits at a time from a word-aligned address, with a byte-enable signal per lane. A word at address `0x20000004` is one bus transaction. A word at `0x20000005` straddles two bus words, so hardware that supports it must perform several transactions and stitch the pieces together, and hardware that does not support it raises a fault. Alignment rules let the compiler assume the cheap case.

The assumption is binding. If you create a `uint32_t *` that is not suitably aligned, C11 (§6.3.2.3) says the behaviour is undefined, at the conversion itself, before any dereference. "It works on x86" means only that one processor tolerates the access the compiler happened to generate.

`_Alignof(max_align_t)` is the strictest alignment any standard scalar type needs, and `malloc` returns memory suitable for it. Anything stricter (a 32-byte cache line, a DMA buffer) needs `_Alignas`, `aligned_alloc` or manual arrangement.

## 2. The struct layout algorithm

The C standard (§6.7.2.1) guarantees only this much about a struct:

1. members are placed at increasing addresses in declaration order;
2. there is no padding before the first member, so a pointer to the struct, converted, points at it;
3. there may be unnamed padding after any member, including the last.

*How much* padding is decided by the platform's ABI (application binary interface), the document that lets code from different compilers call each other. Every ABI you are likely to meet uses the same simple algorithm. Let member $i$ have size $s_i$ and alignment $a_i$, and let $o_i$ be the first byte after the previous member ($o_1 = 0$). Then

$$\text{offset}_i = \left\lceil \frac{o_i}{a_i} \right\rceil a_i, \qquad o_{i+1} = \text{offset}_i + s_i$$

The struct's alignment is the largest member alignment, $A = \max_i a_i$, and its size is the end of the last member rounded up to that:

$$\text{sizeof} = \left\lceil \frac{o_{n+1}}{A} \right\rceil A$$

Apply it by hand to this type:

```c
/* examples/layout.c */
struct wasteful {
    uint8_t a;
    uint32_t b;
    uint8_t c;
    uint16_t d;
};
```

| Member | $o_i$ | $a_i$ | offset | next $o$ |
|---|---|---|---|---|
| `a` | 0 | 1 | 0 | 1 |
| `b` | 1 | 4 | $\lceil 1/4 \rceil \cdot 4 = 4$ | 8 |
| `c` | 8 | 1 | 8 | 9 |
| `d` | 9 | 2 | $\lceil 9/2 \rceil \cdot 2 = 10$ | 12 |

$A = 4$ and $\lceil 12/4 \rceil \cdot 4 = 12$. The members need 8 bytes; 4 of the 12 are padding.

```mermaid
flowchart LR
  subgraph W["struct wasteful: 12 bytes"]
    direction LR
    w0["0: a"] --- w1["1-3: padding"] --- w4["4-7: b"] --- w8["8: c"] --- w9["9: padding"] --- w10["10-11: d"]
  end
  subgraph R["struct reordered: 8 bytes"]
    direction LR
    r0["0-3: b"] --- r4["4-5: d"] --- r6["6: a"] --- r7["7: c"]
  end
```

### Why there is padding at the end

In an array, element $k$ starts at exactly $k \cdot$ `sizeof(T)` bytes from the beginning; arrays have no padding of their own. For every element to be aligned, `sizeof(T)` must be a multiple of `_Alignof(T)`. Consider

```c
struct inner { uint32_t x; uint8_t y; };   /* 5 bytes of data, size 8 */
```

Without three trailing bytes, `pair[1].x` would sit at offset 5.

### Nesting

A struct member is placed like any other: it has a size (including its own tail padding) and an alignment (its largest member's). The outer struct never reaches inside to reuse the inner tail padding.

```c
struct outer {
    char tag;          /* offset 0                        */
    struct inner in;   /* offset 4, size 8, alignment 4   */
    uint8_t z;         /* offset 12, not 9                */
};                     /* size 16                         */
```

### The answer depends on the ABI

Offsets are a property of a *target*, not of C. Pointers and `long` are 8 bytes on 64-bit Linux and macOS and 4 bytes on Cortex-M.

```c
struct ptr_mix { char tag; void *ptr; char end; };
/* LP64 host: offsets 0, 8, 16  -> size 24 */
/* Cortex-M:  offsets 0, 4, 8   -> size 12 */
```

Even fixed-width types are not fully safe: `double` and `uint64_t` are 8-byte aligned in the 32-bit Arm procedure call standard (AAPCS32), while the classic 32-bit x86 System V ABI aligns them to 4 inside a struct. `examples/abi_check.c` states the Arm facts as compile-time assertions and `make arm-check` compiles it with the cross compiler: nothing runs, and if it compiles the numbers are right.

### Ask the compiler

Predict first, then check. `offsetof(type, member)` from `<stddef.h>` and `_Alignof` are compile-time constants, so they can appear in `_Static_assert`:

```c
/* examples/layout.c */
_Static_assert(offsetof(struct wasteful, b) == 4, "unexpected padding");
_Static_assert(sizeof(struct reordered) == 8, "reordered must stay 8 bytes");
```

A static assertion costs no code and no RAM, and it fails the build on the day someone adds a member or ports to a new target. Put one next to every struct whose layout anything else depends on: a register block, a DMA descriptor, an image header shared with a bootloader.

To see holes without writing a program, GDB's `ptype /o` prints them (this is its real output for the binary built from `layout.c`):

```text
/* offset      |    size */  type = struct wasteful {
/*      0      |       1 */    uint8_t a;
/* XXX  3-byte hole      */
/*      4      |       4 */    uint32_t b;
/*      8      |       1 */    uint8_t c;
/* XXX  1-byte hole      */
/*     10      |       2 */    uint16_t d;

                               /* total size (bytes):   12 */
                             }
```

It also works with `arm-none-eabi-gdb` on a firmware ELF file, which answers the question for the target and not the host. Alternatives are `clang -Xclang -fdump-record-layouts`, the warning `-Wpadded` (too noisy to leave on, useful for one audit) and `pahole` on Linux.

### Requesting more alignment

`_Alignas(n)` on a member or variable raises its alignment (it can never lower it). `<stdalign.h>` provides the spellings `alignas` and `alignof`.

```c
struct over_aligned {
    uint8_t flags;
    _Alignas(16) uint8_t data[20];  /* offset 16; struct align 16, size 48 */
};
```

The whole struct inherits the alignment, so the size rounds up from 36 to 48. You use this for DMA buffers whose controller demands burst alignment, for cache-line alignment on processors with data caches, and for thread stacks (Arm requires 8-byte stack alignment at public interfaces).

## 3. Member order and the cost of padding

Sorting members by decreasing alignment puts every member at an offset that is already a multiple of its alignment, because everything before it has a size that is a multiple of an equal or larger power of two. The only padding left is at the end. Applied to `struct wasteful`: `b`, `d`, `a`, `c` gives offsets 0, 4, 6, 7 and size 8.

When does it matter?

- **Many instances.** 4 bytes saved in a log index with 2,000 entries is 8,000 bytes, which on a microcontroller with 128 KB of SRAM is about 6 % of the memory.
- **Hot arrays.** Smaller elements mean more per cache line on a processor with a data cache.
- **Single instances.** It usually does not matter. Group members by meaning and let the padding be.

Do **not** reorder a struct whose layout is already a contract: a register block, a structure passed to a library compiled separately, anything written to flash by an earlier firmware version. The compiler may not reorder for you, precisely so that such contracts can exist.

Padding also has a security consequence. Padding bytes hold whatever was in memory before, and C11 (§6.2.6.1) says they take *unspecified* values when you store to the struct or one of its members. If you `memcpy` a struct to a radio packet or a user-space buffer, you transmit fragments of old stack data. Serialize member by member (section 8), or at least `memset` the whole object first and know that the standard still does not promise the zeros survive later stores.

## 4. Packed structs and unaligned access

GCC and Clang let you turn padding off:

```c
/* examples/packed.c */
struct __attribute__((packed)) squeezed {
    uint8_t type;
    uint32_t value;
    uint16_t crc;
};
_Static_assert(sizeof(struct squeezed) == 7, "packed: no padding at all");
```

`packed` sets the alignment of every member to 1, and therefore the alignment of the struct to 1. It is an extension, not ISO C; other compilers spell it `#pragma pack` or `__packed`.

It changes two things, and the second is the one people forget. It removes padding, and it obliges the compiler to *access* the members as possibly unaligned. What code that produces depends on the core. This is `arm-none-eabi-gcc -O1` reading a packed `uint32_t` at offset 1 (the function `read_member` in `examples/qemu/unaligned.c`):

```text
Cortex-M3                      Cortex-M0
ldr.w  r0, [r0, #1]            ldrb  r3, [r0, #1]
bx     lr                      ldrb  r2, [r0, #2]
                               lsls  r2, r2, #8
                               orrs  r2, r3
                               ldrb  r3, [r0, #3]
                               lsls  r3, r3, #16
                               orrs  r3, r2
                               ldrb  r0, [r0, #4]
                               lsls  r0, r0, #24
                               orrs  r0, r3
                               bx    lr
```

On Cortex-M3 the hardware handles one unaligned `LDR`. On Cortex-M0, which cannot, the compiler loads four bytes and assembles them. Direct member access is therefore correct on both, but on M0 it costs roughly ten instructions instead of one, plus code size at every access site. It also is not atomic on either core: an interrupt, or a second bus master, can observe or cause a half-updated value.

### What faults, and where

| Access | Cortex-M0 / M0+ (Armv6-M) | Cortex-M3 / M4 (Armv7-M) |
|---|---|---|
| Byte load or store | fine | fine |
| `LDR`, `STR`, `LDRH`, `STRH` at an unaligned address | HardFault | works on Normal memory, extra bus transactions; faults if `SCB->CCR.UNALIGN_TRP` is set |
| `LDRD`, `STRD`, `LDM`, `STM`, `PUSH`, `POP` | HardFault (those that exist) | always faults if not word-aligned |
| `LDREX`/`STREX`, FPU loads and stores | not available | require natural (word) alignment |

On Armv7-M the fault is a UsageFault with the `UNALIGNED` bit set in the fault status register (bit 24 of `SCB->CFSR`); if UsageFault is not enabled it escalates to HardFault. Unaligned access is supported only for Normal memory, so never rely on it for peripheral registers.

You can watch this without hardware. `make qemu` in `examples/` runs the same bare-metal program on two emulated boards:

```text
== Cortex-M0 (-M microbit)
packed member read: 0x11223344
LDR from buf+1:     
HardFault
== Cortex-M3 (-M mps2-an385)
packed member read: 0x11223344
LDR from buf+1:     0x11223344
LDRD from buf+1:    
HardFault
CFSR = 0x01000000
```

The M0 dies on the first misaligned `LDR`. The M3 survives it and dies on `LDRD`. This is emulation, which models the architectural rule; no physical board was run.

The trap on the M4 is that *you do not choose the instruction*. Compiled at `-O2` for `cortex-m4`:

```text
*(const uint64_t *)p   ->   ldrd r0, [r0]              faults if p is misaligned
memcpy(&v, p, 8)       ->   mov r3, r0
                            ldr r0, [r0]      @ unaligned
                            ldr r1, [r3, #4]  @ unaligned   works
```

The cast promises the compiler that `p` is 8-byte aligned, so it uses the two-word instruction. The `memcpy` makes no promise, so the compiler picks instructions that are safe. Code that "worked on the M4" for years can start faulting after a compiler upgrade or an optimization change that merges two loads.

### The dangerous pointer

The compiler knows a packed member is unaligned only while it can see that it *is* a packed member. Take its address and that knowledge is lost: the result has type `uint32_t *`, which promises 4-byte alignment to every function that receives it. `make warn-packed` shows the diagnostic:

```text
bug_packed_addr.c:11:12: warning: taking address of packed member of 'struct frame' may result
in an unaligned pointer value [-Waddress-of-packed-member]
```

The warning is not exhaustive: a detour through `void *` can silence it without fixing anything. The fixes are to copy the member to an aligned local, operate, and copy back, or to `memcpy` from the member's byte offset:

```c
/* examples/packed.c */
uint32_t tmp = s.value;   /* the compiler emits a safe load */
add_one(&tmp);            /* tmp is properly aligned        */
s.value = tmp;            /* and a safe store               */
```

### When packing is acceptable

Packing is reasonable when an external format is already byte-packed (USB descriptors are the classic case), the code is tied to one compiler family, the byte order matches or is converted explicitly, and no member address escapes. It is a poor way to save RAM (reorder first), wrong for register blocks (register structs are naturally aligned already, and packing can make the compiler access a 32-bit register as four bytes, which many peripherals reject), and never a substitute for byte-order conversion.

## 5. Bit-fields

A bit-field is a struct member with a declared width in bits:

```c
/* examples/bitfields.c */
struct ctrl_bits {
    uint32_t mode : 2;
    uint32_t enable : 1;
    uint32_t channel : 5;
    uint32_t count : 12;
};
```

The compiler packs adjacent fields into an *addressable storage unit* and generates the shifting and masking for you. You cannot take a bit-field's address or apply `sizeof` or `offsetof` to it. An unnamed field (`uint32_t : 3;`) reserves bits, and `uint32_t : 0;` forces the next field into a new unit.

The appeal is that `reg.channel = 19` reads better than mask arithmetic. The problem is what C11 (§6.7.2 and §6.7.2.1, collected in Annex J.3.9) leaves to each implementation:

| Property | Freedom the implementation has |
|---|---|
| Allocation order | first field in the least significant bits, or the most significant |
| Straddling | a field that does not fit may be split across units or moved to the next one |
| Unit size and alignment | unspecified |
| Signedness of plain `int` fields | `int flag : 1` may hold {0, 1} or {0, −1} |
| Allowed types | `_Bool`, `signed int`, `unsigned int`; anything else (such as `uint8_t`) is an extension |

The real output of `bitfields.c` on x86-64 with GCC, after storing mode 2, enable 1, channel 19, count `0xABC`:

```text
bit-field image : 0x000abc9e
mask/shift word : 0x000abc9e
sizeof two_wide : 8
plain int :1 after storing 1 reads -1
```

The first two lines agree because this ABI allocates from the least significant bit. A big-endian ABI typically allocates from the most significant bit, and the same declaration then describes a different word. `two_wide` (two 20-bit fields) took 8 bytes because the second field was not split. The last line is the signedness trap: a one-bit signed field holds only 0 and −1, so `if (p.flag == 1)` is never true. Always write `unsigned` or `_Bool`.

This is why **wire formats and portable register overlays must not be built on bit-fields**. A register has its bits where the silicon put them; a bit-field has its bits where the compiler put them. Those coincide only by the ABI's choice. There is a second, subtler problem for registers: writing one bit-field is a read-modify-write of the whole unit, the access width chosen for a `volatile` bit-field is an ABI matter (AAPCS asks for the declared container's width; GCC has `-fstrict-volatile-bitfields`), and registers with write-1-to-clear bits are corrupted by an innocent update of a neighbour. Each assignment to two fields is also two separate bus writes where one was intended.

You will see bit-fields in vendor headers: Arm's CMSIS `core_cm4.h` declares unions such as `APSR_Type` with bit-fields for core status registers. That header is written for a known set of compilers and one ABI, which is a legitimate position for a vendor and not for your protocol code. The STM32 peripheral definitions take the other route, plain `uint32_t` members with `_Pos` and `_Msk` constants:

```c
reg = (2u << CTRL_MODE_Pos) | (1u << CTRL_ENABLE_Pos) | (19u << CTRL_CHANNEL_Pos);
```

Bit-fields remain a fine choice for compact flags that never leave the program.

## 6. Unions

A `union` declares members that all start at offset 0 and share storage. Its size is at least that of its largest member, rounded to the strictest alignment among them. At any moment the bytes mean one thing.

### Tagged unions

The common, safe use is a **tagged union** (discriminated union, variant): a struct holding an enumeration that records which member is live, next to the union.

```c
/* examples/unions.c */
struct event {
    enum event_kind kind; /* the tag says which union member is live */
    union {
        struct { uint8_t pin; bool pressed; } button;
        struct { uint8_t channel; uint16_t raw; } adc;
        struct { uint32_t code; } fault;
    } as;
};
```

One queue now carries three kinds of event in 8 bytes each. Three rules keep it honest:

1. Set tag and payload together, ideally in one initializer: `{.kind = EVENT_ADC, .as.adc = {.channel = 2, .raw = 3021}}`.
2. Read a member only after checking the tag.
3. `switch` on the tag **without a `default`**. With `-Wall`, the compiler then warns when someone adds a kind and forgets this switch. Handle the impossible value after the switch, because a tag that arrived from corrupted memory or an untrusted source can be anything.

C does not check any of this. The discipline is yours; C++'s `std::variant` exists to enforce it.

### Type punning

Sometimes you want the bits of one type viewed as another: the IEEE 754 encoding of a `float`, for instance. In C, reading a union member other than the one last stored reinterprets the bytes in the new type (C11 §6.5.2.3, footnote 95), with the usual caveat that the result could be a trap representation for exotic types.

```c
/* examples/unions.c */
union { float f; uint32_t u; } pun = {.f = f};
return pun.u;                     /* valid C */

uint32_t u;
memcpy(&u, &f, sizeof u);         /* valid C and C++ */
return u;
```

**In C++ the union version is undefined behaviour**: only one member is active, and reading another is not allowed (with a narrow exception for structs sharing a common initial sequence, a rule C has too). Since firmware headers are often compiled as both languages, prefer `memcpy`; C++20 adds `std::bit_cast`. The third option, `*(uint32_t *)&f`, is undefined in both languages because it accesses a `float` object through an incompatible type (the effective type rule, §6.5), and an optimizer is entitled to reorder or delete accesses on that basis. Compilers replace a small fixed-size `memcpy` with a register move or a load, so it costs nothing.

A union does not convert byte order or add alignment safety. Overlaying `uint32_t` on `uint8_t[4]` gives host-order results, so it is as non-portable as a cast, merely better defined.

## 7. Byte order

A 32-bit value occupies four addresses. Which byte goes at the lowest one is a convention:

```text
value 0x11223344          address:  A    A+1  A+2  A+3
little-endian (LSB first)           44   33   22   11
big-endian    (MSB first)           11   22   33   44
```

In general, little-endian stores byte $k$ (bits $8k$ to $8k+7$) at address $A+k$; big-endian stores it at $A+3-k$. x86-64, Apple Silicon and STM32 microcontrollers are little-endian. Internet protocol headers use big-endian, called **network byte order** (RFC 791, Appendix B). Many file formats and USB are little-endian; many sensor chips send their registers most significant byte first. You must read each specification; there is no default.

Byte order is invisible to arithmetic. `x >> 24` yields the most significant byte on every machine, because shifts operate on values. It becomes visible only when you look at memory or move bytes between machines:

```c
/* examples/endian.c */
const unsigned char *b = p;   /* any object may be inspected as bytes */
```

```text
x in host memory   44 33 22 11
host is little-endian
htonl(x) memory    11 22 33 44
put_be32(x)        11 22 33 44
get_be32 = 0x11223344, get_le32 = 0x44332211, ntohl(net) = 0x11223344
```

The POSIX functions `htons`, `htonl`, `ntohs` and `ntohl` ("host to network short/long") convert 16- and 32-bit values between host and network order. `htonl(x)` returns a value whose *in-memory bytes* are big-endian: on a little-endian host it swaps, on a big-endian host it does nothing. They come from `<arpa/inet.h>`, which a bare-metal target may not have, and they cover neither little-endian formats nor 64 bits. `htobe32` and relatives are non-standard and differ between Linux and macOS. A converted value is also an easy thing to convert twice or forget, since it has the same type as an unconverted one.

## 8. Serialization: from bytes to values

**Serialization** turns values into a defined byte sequence; deserialization reverses it. The portable method never reinterprets memory. It builds values from bytes by arithmetic:

```c
/* examples/wire.h */
static inline void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static inline uint32_t get_be32(const uint8_t *p)
{
    /* Cast BEFORE shifting: p[0] would otherwise promote to (signed) int. */
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}
```

The cast in `get_be32` is required. A `uint8_t` operand is promoted to `int`; if `p[0]` is `0x80` or more, shifting it left by 24 overflows a 32-bit `int`, which is undefined.

Signed fields need one more step. The wire carries a two's-complement bit pattern; converting a `uint16_t` above `INT16_MAX` to `int16_t` is implementation-defined, so `to_i16` in `wire.h` computes the value arithmetically.

This costs less than it looks. At `-O2` for `cortex-m4`, GCC recognizes the whole of a big-endian 32-bit load as two instructions:

```text
ldr  r0, [r0]   @ unaligned
rev  r0, r0
```

For `cortex-m0`, where the unaligned load is impossible, it emits four byte loads. You write one source and the compiler chooses what is legal.

### Why casting the buffer to a struct pointer is wrong

```c
const struct header *h = (const struct header *)rx_buffer;   /* don't */
```

Four independent defects, any one of which is enough:

1. **Layout.** The struct has padding that the wire does not, so members after the first hole read the wrong bytes.
2. **Byte order.** Multi-byte members are read in host order.
3. **Alignment.** `rx_buffer` (or an offset into it) may not satisfy the struct's alignment: undefined behaviour in C, a HardFault on Cortex-M0.
4. **Aliasing.** The bytes' effective type is `uint8_t`; reading them through a `struct header` lvalue violates C11 §6.5 and licenses the optimizer to assume the buffer writes and the struct reads are unrelated.

`packed` fixes 1 and arguably 3, never 2, and leaves 4. A little-endian packed struct on a little-endian target is what much firmware does, and it relies on compiler behaviour beyond the standard. If a codebase does that, `memcpy` into a local struct first (which removes 3 and 4), assert the size and offsets, and reject big-endian builds explicitly.

`make bug-ub` shows the sanitizer catching defect 3 on a host that would otherwise run it silently (address shortened):

```text
bug_misaligned.c:14:40: runtime error: member access within misaligned address 0x7ffc...1141
for type 'const struct header', which requires 4 byte alignment
```

## 9. Designing wire formats and on-flash records

Data that leaves the program outlives the code that wrote it. A record in flash will be read by next year's firmware, and a packet by someone else's implementation. Write the format down as a table first, then implement the table. Decide:

- **Explicit widths.** `uint16_t`, `uint32_t`. Never `int`, `long`, `size_t`, `bool` or an `enum`, whose sizes belong to the compiler.
- **Explicit byte order**, one for the whole format.
- **Signedness, units and scale.** "Temperature, signed 16-bit, hundredths of a degree Celsius" leaves nothing to guess. Fixed-point integers avoid floating-point format questions.
- **Identification.** A magic byte or number rejects data that is not yours.
- **A version**, and a rule for evolving: for example "newer versions only append fields".
- **A length**, so that an old reader can skip a newer record.
- **Erased and torn states.** Erased NOR flash reads as all ones, so `0xFF` should not look like a valid record. A power failure can leave a record half written.
- **Integrity.** A checksum or CRC over the record detects corruption and torn writes. The formats in this chapter's code omit it to keep attention on layout; a real stored or transmitted format should not.

Offsets then become named constants that the compiler checks against each other:

```c
/* examples/record.h */
_Static_assert(REC_OFF_UPTIME + 4 == REC_V1_SIZE, "v1 layout");
_Static_assert(REC_OFF_HUMIDITY == REC_V1_SIZE, "v2 appends to v1");
_Static_assert(REC_OFF_HUMIDITY + 2 == REC_V2_SIZE, "v2 layout");
```

A decoder treats its input as hostile, even from your own flash. The order of checks matters: confirm that a byte exists before reading it, and confirm that a length is plausible before using it.

```mermaid
flowchart TD
  A["input pointer and length"] --> B{"at least 3 bytes?"}
  B -- no --> T["TRUNCATED"]
  B -- yes --> C{"magic correct?"}
  C -- no --> M["BAD_MAGIC"]
  C -- yes --> D{"version nonzero?"}
  D -- no --> V["BAD_VERSION"]
  D -- yes --> E{"length legal for version?"}
  E -- no --> L["BAD_LENGTH"]
  E -- yes --> F{"length <= bytes available?"}
  F -- no --> T
  F -- yes --> G["read fields, write output, report bytes used"]
```

Write the output only after every check has passed, so a caller never sees a half-filled result. Return how many bytes were consumed, so records can be walked back to back.

The in-memory struct and the wire format are **separate things**. The struct is shaped for the program (host types, best member order, a `bool` for "has humidity"); the format is shaped for the medium. The codec is the only code that knows both. General serializers such as Protocol Buffers or CBOR (RFC 8949) exist for richer data; firmware with a few fixed records usually writes its codec by hand.

## 10. Working with structs: initialization, copying, flexible arrays

### Initializers and compound literals

A **designated initializer** names the members it sets; all others are zero-initialized. It survives reordering, which a positional initializer does not.

```c
/* examples/features.c */
struct uart_config cfg = {.baud = 115200, .data_bits = 8, .stop_bits = 1};
```

A **compound literal**, `(struct T){...}`, creates an unnamed object. At block scope it lives until the enclosing block ends, so do not return its address. It is handy for passing a configuration or assigning a whole struct:

```c
uart_print(&(struct uart_config){.baud = 57600, .data_bits = 7, .parity = true});
ring = (struct ring){0};   /* reset every member */
```

### Assignment and comparison

`copy = cfg;` copies all members. Structs can also be passed and returned by value. The copy is shallow: a pointer member is copied, not what it points to, and two owners of one allocation is a use-after-free waiting to happen. Large structs passed by value cost stack and time; pass `const struct T *`.

There is no `==` for structs. The tempting substitute is wrong:

```c
/* examples/features.c */
memset(&a, 0x00, sizeof a);
memset(&b, 0xAA, sizeof b);
a.channel = b.channel = 3;
a.value = b.value = 1000;
```

```text
members equal: 1, memcmp equal: 0
```

`memcmp` compares padding, whose values are unspecified. Write an `equals` function that compares members. The same applies to hashing and to computing a CRC over a struct image. Unions are worse: bytes beyond the live member are unspecified too.

### Flexible array members

The last member of a struct with at least one other named member may be an array of unspecified length:

```c
/* examples/features.c */
struct packet {
    uint16_t len;
    uint8_t type;
    uint8_t data[]; /* flexible array member: must be last */
};

struct packet *p = malloc(sizeof *p + len);
```

Header and payload are then one allocation, one `free`, contiguous in memory. `sizeof` ignores the array, but may include padding: here `offsetof(struct packet, data)` is 3 while `sizeof(struct packet)` is 4. Allocating `sizeof *p + len` is at worst one byte generous and always sufficient; computing *wire* lengths with `sizeof` here would be off by one. Assignment copies only the fixed part. Such a struct cannot be an array element or a member of another struct. The old idiom `data[1]` or `data[0]` is pre-C99 or a GNU extension; use `[]`. When `len` comes from input, bound it before the addition so that it cannot overflow.

## 11. Opaque types

A declaration `struct movavg;` with no member list creates an **incomplete type**. Code can declare and pass pointers to it but cannot dereference one, take `sizeof`, or declare a variable of it. Put the declaration in the header and the definition in one `.c` file and you have C's encapsulation mechanism:

```c
/* examples/movavg.h */
struct movavg; /* incomplete type: size unknown outside movavg.c */

struct movavg *movavg_acquire(size_t window);
void movavg_release(struct movavg *f);
int32_t movavg_push(struct movavg *f, int16_t sample);
```

Callers cannot depend on members, so the implementation can change them without touching callers, and invariants (`sum` matches `hist`) cannot be broken from outside. The standard library's `FILE *` is used the same way, although C does not require it to be incomplete.

Because callers do not know the size, someone inside must provide storage. `malloc` is one answer. In firmware a static pool is common:

```c
/* examples/movavg.c */
static struct movavg pool[MOVAVG_POOL];
```

The cost is a fixed maximum number of instances and a function call for every access (link-time optimization can remove the latter). The naming convention `typedef struct movavg movavg_t;` is common but the `_t` suffix is reserved by POSIX, so this book writes `struct movavg *`.

## Worked example

The task: a sensor node logs readings; a host decodes the log. The format, all big-endian:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 1 | magic `0x5E` |
| 1 | 1 | version |
| 2 | 1 | total record length |
| 3 | 2 | sensor id |
| 5 | 1 | flags |
| 6 | 2 | temperature, signed, 0.01 °C |
| 8 | 4 | uptime in ms |
| 12 | 2 | relative humidity, 0.01 % (version ≥ 2) |

The sensor id at offset 3 is deliberately misaligned, as fields in real formats often are.

**The in-memory type** (`examples/record.h`) is ordered for the host, widest first, and carries a `has_humidity` flag that exists nowhere on the wire.

**The encoder** (`examples/record.c`) picks version 1 or 2, checks capacity before writing anything, then stores each field with a `put_be` helper.

**The decoder** follows the flowchart in section 9. Its core:

```c
/* examples/record.c */
    struct reading r = {
        .sensor_id = get_be16(in + REC_OFF_SENSOR),
        .flags = in[REC_OFF_FLAGS],
        .temp_centi_c = to_i16(get_be16(in + REC_OFF_TEMP)),
        .uptime_ms = get_be32(in + REC_OFF_UPTIME),
        .has_humidity = version >= 2,
    };
```

`make run` produces, for one record of each version:

```text
log (26 bytes): 5e 01 0c 12 34 81 ff 38 01 02 03 04 5e 02 0e 00 07 00 09 29 05 26 5c 00 11 94
offset  0: sensor 4660 flags 0x81 temp -200 uptime 16909060
offset 12: sensor 7 flags 0x00 temp 2345 uptime 86400000 rh 4500
```

Read the first record by eye: length `0c` = 12; sensor `12 34`; temperature `ff 38` = 65336 − 65536 = −200, that is −2.00 °C.

**The test** (`examples/record_test.c`) compares against byte arrays typed out from the format table. It does not merely round-trip: an encoder and decoder that share the same byte-order mistake round-trip perfectly. Golden bytes pin the format, and because neither codec nor test ever reads a multi-byte value out of memory in host order, the expectations are the same on a little- or big-endian host. (That is a property of the code by construction; it was run only on a little-endian machine.) The test also feeds every truncated prefix, placed at the very end of an array so that AddressSanitizer would catch an over-read, and a "version 3" record with extra bytes.

```text
record_test: all checks passed
```

**The version that fails.** `examples/cast_bug.c` decodes the same bytes by copying them into a struct that mirrors the field order:

```text
expected        : sensor 0x1234 flags 0x81 temp   -200 uptime 0x01020304
natural  size 16: sensor 0x8134 flags 0xff temp    513 uptime 0x00000000
packed   size 12: sensor 0x3412 flags 0x81 temp  14591 uptime 0x04030201
```

Trace the natural struct. Its `sensor_id` is at offset 4, not 3, so it reads bytes `34 81`, little-endian `0x8134`. Everything after is shifted, and `uptime_ms` lands at offset 12, beyond the record. The packed struct has the right offsets and the right size, and every multi-byte value is still byte-reversed. It uses `memcpy` rather than a pointer cast, so these are the *well-defined* failures; the cast adds the undefined ones.

## Common mistakes

**1. Treating `sizeof(struct)` as the message length.**
*Symptom:* the receiver sees extra bytes, or rejects every packet as too long. *Cause:* padding, often only at the end. *Fix:* define the wire size as a constant derived from the format table and serialize field by field. *Earlier:* `_Static_assert` on sizes; a golden-bytes test.

**2. Casting a receive buffer to a struct pointer.**
*Symptom:* works on the laptop; wrong values or HardFault on the target, sometimes only for some offsets. *Cause:* padding, byte order, alignment, aliasing (section 8). *Fix:* decode with shifts, or at minimum `memcpy` into a local. *Earlier:* run host tests with `-fsanitize=undefined`; compile with `-Wcast-align=strict` (GCC).

**3. Passing `&packed.member` to a function.**
*Symptom:* HardFault inside a perfectly ordinary function, far from the packed struct. *Cause:* a misaligned pointer whose type claims alignment. *Fix:* copy to an aligned local. *Earlier:* never silence `-Waddress-of-packed-member`; treat it as an error.

**4. Comparing or checksumming structs with `memcmp`.**
*Symptom:* "configuration changed" on every boot, causing needless flash erases. *Cause:* padding bytes differ. *Fix:* compare members; compute CRCs over serialized bytes. *Earlier:* review rule: no `memcmp` on a struct type.

**5. Using bit-fields to mirror a protocol or register.**
*Symptom:* fields appear swapped after changing compiler or target; a status flag clears itself. *Cause:* implementation-defined allocation; hidden read-modify-write. *Fix:* masks and shifts on a fixed-width integer. *Earlier:* ban bit-fields in interface headers.

**6. Shifting a byte into the sign bit.**
*Symptom:* UBSan reports a left shift that cannot be represented; values above `0x7FFFFFFF` behave oddly in 64-bit code (they sign-extend). *Cause:* `p[0] << 24` is `int` arithmetic. *Fix:* `(uint32_t)p[0] << 24`. *Earlier:* test with all-`0xFF` input under UBSan.

**7. Converting byte order twice, or not at all.**
*Symptom:* port 8080 shows up as 36895. *Cause:* `htons` applied in two layers or neither; the type does not record it. *Fix:* convert only at the serialization boundary; keep host values everywhere else. *Earlier:* test against literal bytes, not against your own converter.

**8. Trusting a length field.**
*Symptom:* crash or information leak on a corrupted record. *Cause:* length used to index or copy before comparing with the bytes present. *Fix:* validate as in section 9; write `n > len - header` after establishing `len >= header`, which cannot wrap. *Earlier:* truncation tests for every prefix; fuzzing.

## In industry

- **Peripheral register blocks.** CMSIS device headers describe each peripheral as a struct of `volatile uint32_t` members, for example `GPIO_TypeDef` in `stm32f446xx.h`, with each member's offset in a comment. This is the legitimate use of struct overlay: one target, natural alignment, a layout fixed by the ABI and checkable with `offsetof`.
- **Operating systems.** The Linux kernel marks on-wire types (`__be32`, `__le16`) so that the static checker `sparse` can flag missing conversions, and provides `get_unaligned()` for misaligned data. Its document "Unaligned Memory Accesses" is worth reading in full.
- **Network stacks.** lwIP declares protocol headers as packed structs through compiler-specific macros and converts fields with `lwip_htons` and friends: a deliberate trade of standard portability for speed and readability, confined to one layer.
- **Bootloaders and update formats.** An image header read by a bootloader and written by a build script is a wire format between C and Python (`struct.pack` with an explicit `<` or `>`). MCUboot's image header is a public example worth studying.
- **RTOS APIs.** FreeRTOS hands out queue and task handles that are pointers to structures the application cannot see into, and offers `Static` creation functions for caller-provided memory.
- **Vehicle and industrial buses.** CAN signal definitions specify start bit, length and byte order per signal (the DBC convention calls them "Intel" and "Motorola"), decoded with shifts and masks generated by tools.
- **Tools.** `pahole` for layout audits, `-fsanitize=undefined,address` in host tests, Wireshark for checking your bytes against a second interpreter, and fuzzers (libFuzzer) against decoders.

## Reading the documentation

**The C standard.** The free draft N1570 (C11) is at `www.open-std.org/jtc1/sc22/wg14`. Read §6.7.2.1 "Structure and union specifiers" (member order, padding, bit-fields, flexible arrays), §6.2.6.1 (representations and padding values), §6.5 paragraphs on effective type, §6.5.2.3 (union access, including the punning footnote), §6.2.8 "Alignment of objects", §6.3.2.3 (pointer conversions) and Annex J, which lists every unspecified, undefined and implementation-defined behaviour in one place.

**The ABI.** "Procedure Call Standard for the Arm Architecture" (AAPCS32, published in Arm's `abi-aa` repository on GitHub). The sections on data types and alignment, composite types and bit-fields give the actual rules that this chapter's algorithm summarizes. When the standard says "implementation-defined", the ABI and the compiler manual are where the definition lives.

**The compiler manual** (`gcc.gnu.org/onlinedocs`): "Common Type Attributes" for `packed` and `aligned`; "Structures, Unions, Enumerations, and Bit-Fields" under C implementation-defined behavior; "ARM Options" for `-mno-unaligned-access`; "Warning Options" for `-Waddress-of-packed-member` and `-Wcast-align`.

**The processor.** For STM32F4, ST's programming manual PM0214, section "Address alignment", states which instructions tolerate misalignment; the descriptions of the CCR and CFSR registers cover `UNALIGN_TRP` and `UNALIGNED`. For Cortex-M0 parts, the corresponding manual (PM0215 for STM32F0) says unaligned accesses fault. Search within the PDF for "unaligned" and read every hit; there are not many.

The ST document numbers and section titles above were not checked against copies while writing (unverified); confirm them on `www.st.com`.

**A device datasheet or protocol specification.** Look first for the byte order statement (often one sentence near the start, or only a timing diagram showing MSB first), then the field table. If neither states the order of bytes within a multi-byte field, find a worked example in the document and check your decoder against it.

## Practical lab

Implement the codec for a small on-flash event log: variable-length little-endian records carrying a tagged union, a decoder that rejects damaged input without reading past it, a log scanner, and one struct you must shrink by reordering. Sanitizer-backed acceptance tests are provided and fail on the starter. See [lab.md](lab.md).

## Exercises

[exercises.md](exercises.md) has twelve problems, from hand layout to reading compiler output. Worked solutions are kept separately in `solutions/`; attempt each problem before opening them.

## Knowledge check

[quiz.yaml](quiz.yaml), or run `eng quiz tb-1-05-structs-unions-layout-endianness`. Flashcards are in [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers are in [interview.yaml](interview.yaml).

1. Why is `sizeof(struct { char a; int b; char c; })` usually 12, and how would you make it smaller?
2. You receive a binary packet. Why not cast the buffer to a struct pointer?
3. What does `__attribute__((packed))` do, and what can go wrong on a Cortex-M?
4. Would you use bit-fields to describe a hardware register? Why or why not?
5. Write a function that reads a big-endian 32-bit value from a byte buffer.
6. What is a tagged union and what bugs does the tag not prevent?
7. How would you design a configuration record that must survive firmware updates?
8. How do you hide a data structure's implementation in C, and what does it cost without a heap?

## Summary

- Each member is placed at the next multiple of its alignment; the struct's size is a multiple of its own alignment, the largest among its members. The exact numbers belong to the ABI, so assert them.
- Sorting by decreasing alignment minimizes padding. Padding holds unspecified bytes: do not compare, hash or transmit them.
- `packed` removes padding and forces the compiler to treat members as unaligned. Their addresses are traps. Cortex-M0 faults on any unaligned access; M4 tolerates single loads and stores only.
- Bit-field layout is implementation-defined; use masks and shifts for anything external.
- A union holds one thing at a time; record which with a tag. Pun with `memcpy` (or a union, in C only).
- Byte order is a property of memory and wires, not of values. Convert by shifting bytes into values at the boundary.
- A wire format is a written table with explicit widths, order, version and length, checked by golden bytes and a decoder that trusts nothing.
- Incomplete types give C real encapsulation.

## References

- ISO/IEC 9899:2011, working draft N1570, §§6.2.6, 6.2.8, 6.3.2.3, 6.5, 6.5.2.3, 6.5.2.5, 6.7.2.1, 6.7.9, 7.19, Annex J. `www.open-std.org/jtc1/sc22/wg14`
- Arm, "Procedure Call Standard for the Arm Architecture" (AAPCS32), `github.com/ARM-software/abi-aa`
- ST, PM0214, *STM32 Cortex-M4 MCUs and MPUs programming manual*; PM0215, Cortex-M0 programming manual for STM32F0
- GCC online documentation, `gcc.gnu.org/onlinedocs`
- RFC 791, *Internet Protocol*, Appendix B "Data Transmission Order", `rfc-editor.org/rfc/rfc791`
- RFC 8949, *Concise Binary Object Representation (CBOR)*, `rfc-editor.org/rfc/rfc8949`
- "Unaligned Memory Accesses", `docs.kernel.org/core-api/unaligned-memory-access.html`
- `byteorder(3)`, `man7.org/linux/man-pages`
- Kernighan and Ritchie, *The C Programming Language*, 2nd ed., chapter 6 "Structures"
- Bryant and O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed., chapters 2 and 3 (byte ordering; heterogeneous data structures and alignment)
- Gustedt, *Modern C*, the chapters on aggregate types and on the C memory model
