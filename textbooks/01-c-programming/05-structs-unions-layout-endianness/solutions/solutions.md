---
id: tb-1-05-structs-unions-layout-endianness-solutions
title: "Solutions: structs, unions, layout and endianness"
type: doc
domain: c
tags: [solutions, structs, endianness]
updated: 2026-12-22
---

# Solutions

Source files for the implementation problems are in this directory. `make test` builds and runs them; `make test SAN=1` adds the sanitizers (run `make clean` between).

## 1. Lay it out

**A** (same on both): `a` 0, `b` 2 (1 byte of padding), `c` 4, `d` 8 (3 bytes), `e` 12; end 13, rounded to **16**, alignment 4.

**B, 64-bit:** `tag` 0, `t` 8, `n` 16, `p` 24; size **32**, alignment 8.
**B, Cortex-M4:** `tag` 0, `t` 8 (AAPCS aligns `uint64_t` to 8), `n` 16, `p` 20; size **24**, alignment 8.

**C** (same on both): the inner struct has size 4 and alignment 2 (3 bytes of data, 1 of tail padding). The array covers 0 to 11, `z` 12, `tail` 16; size **20**, alignment 4.

Reordered A (`d`, `b`, `a`, `c`, `e`): 4 + 2 + 3 = 9, rounded to **12**. Reordered B (`t`, `p`, `tag`, `n`): 64-bit 8 + 8 + 2 = 18, rounded to **24**; Cortex-M4 8 + 4 + 2 = 14, rounded to **16**. `ex01_layout.c` prints the host numbers.

## 2. One word, three views

Little-endian: memory starts `78 56 34 12`. Writing `b[0]` gives `FF 56 34 12`. `h[1]` is bytes 2 and 3; storing `0xABCD` gives `FF 56 CD AB`. So `w=abcd56ff h0=56ff b3=ab` (`ex02_union.c`).

Big-endian: `12 34 56 78`, then `FF 34 56 78`, then `FF 34 AB CD`: `w=ff34abcd h0=ff34 b3=cd`.

Reading a member other than the last one stored reinterprets the object representation (C11 §6.5.2.3, footnote 95). Note that after a store through `b[0]`, the other bytes of the union keep their values here in practice; strictly, §6.2.6.1 lets bytes outside the member last stored take unspecified values. `b[0]` is part of the same array as the bytes it shares the word with, and compilers preserve them, but this is another reason not to build protocols on punning.

## 3. Same source, two cores

On M0 an unaligned `LDR`/`STR` faults, so the compiler loads four bytes, combines them, adds one, and stores four bytes. On M4 it may use one unaligned `LDR`, `ADDS`, one unaligned `STR`. Neither is atomic: load, modify and store are separate instructions, so an interrupt that also changes `ticks` can be lost; on M0 an interrupt can even see a half-written value.

With `increment(&s.ticks)` the callee receives a `uint32_t *` and compiles aligned word accesses. On M0 it faults. On M4 with trapping off a plain `LDR`/`STR` happens to work, but the program already has undefined behaviour, and a different code sequence in the callee could use an instruction that faults.

## 4. The flash that wore out

`config` has padding: 3 bytes after `node_id`, 1 after `led_on` (size 12 for 8 bytes of data). A local filled member by member leaves the padding holding old stack contents, while the stored copy has whatever was written last time (or `0xFF`). `memcmp` sees differences in bytes that carry no information, so it writes; the next call has different garbage and writes again.

Fix: compare members (`ex04_config.c`). `memset` before filling is not a full fix, because padding may take unspecified values at any later store. Better still: do not store the struct image at all. Serialize to a defined format with version, length and CRC, and compare the serialized bytes with the stored bytes; that comparison is exact because a byte array has no padding. Also rate-limit writes and rotate across slots for wear.

## 5. Widths the library forgot

See `ex05_endian.c`. The two traps: each byte must be converted to the destination-width unsigned type before shifting (`(uint64_t)p[i] << 56`, since `int` is only 32 bits), and converting a `uint32_t` above `INT32_MAX` to `int32_t` is implementation-defined. For such a `u`, `~u` lies in `0..INT32_MAX`, so `-(int32_t)~u - 1` is exact with no overflow, including `0x80000000`.

## 6. Decode by hand

Record at offset 0: version 3, length `0x11` = 17 (legal: newer than 2 and at least 14, and 17 bytes are present). Sensor `0x002a` = 42; flags `0x40`; temperature `0xfff6` = −10, that is −0.10 °C; uptime `0x00015180` = 86400 ms; humidity `0x1b58` = 7000, that is 70.00 %. The bytes `aa bb cc` are fields this reader does not know and skips.

At offset 17: magic `5e`, version 1, length `0x0e` = 14. A version 1 record must be exactly 12 bytes, so the result is `REC_BAD_LENGTH` at offset 17 and nothing from it is reported. Accepting it "because there are enough bytes" would hide either a writer bug or corruption. A reader cannot safely resynchronize by trusting that length.

## 7. Review this parser

1. `len` is ignored: an empty buffer reads `rx[1]` out of bounds; `{7, 200}` reads 800 bytes past the end.
2. `value` is at offset 4 in the struct (2 padding bytes), but offset 2 on the wire: every value is wrong.
3. Byte order: on a little-endian host, value 256 reads as `0x00010000`.
4. Alignment: if `rx` is at an odd address, the conversion is undefined and M0 faults. Even when `rx` is word-aligned, the *wire* values at offset 2 are not.
5. Effective type: bytes accessed through a struct lvalue.
6. `const` is preserved and the sum wraps harmlessly (unsigned), so those are not defects; whether wrapping is acceptable is a specification question.

The replacement is `ex07_parse.c`. Note the check `len - 2 < 4 * count` comes after `len >= 2` (no unsigned wrap) and after `count <= 8` (no multiplication surprise).

## 8. Type, length, value

See `ex08_tlv.c`. The invariant that makes it safe: all comparisons subtract from `size` only what has already been shown to fit (`size - *pos - 2 < len`), so nothing wraps. The returned `value` pointer borrows the caller's buffer; document that lifetime.

## 9. A record that outlives its firmware

One reasonable design, little-endian:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 2 | magic (not `0xFFFF`) |
| 2 | 1 | version |
| 3 | 1 | payload length L |
| 4 | 4 | sequence number |
| 8 | 1 | node id |
| 9 | 4 | period, ms |
| 13 | 2 | alarm threshold, signed, scaled |
| 15 | 1 | name length (0..16) |
| 16 | 16 | name, zero-filled, no terminator |
| 32 | 2 | v2: calibration offset, signed |
| 8+L | 4 | CRC-32 over bytes 0 to 7+L |

- v2 reading v1: L is 24; use the default calibration 0.
- v1 reading v2: accept any L of at least 24, verify the CRC over the stated length, ignore the extra bytes. If v1 rewrites the record the calibration is lost; either preserve unknown bytes or document that a downgrade resets it.
- Erased: magic reads `0xFFFF`. Torn or corrupt: CRC mismatch. Also range-check every field after the CRC: a valid CRC only proves the bytes are what some writer wrote.
- Power loss: two slots in **separate erase sectors**. Read both, take the valid one with the newest sequence number (compare with wrap-around arithmetic). Write the new record to the other slot, verify it, and never erase the only valid copy first.

Grade your own design on these five behaviours, not on matching the table.

## 10. The bit-field register

Left open by the standard: which end allocation starts from; whether plain `int mode : 2` is signed (range −2..1 or 0..3); storage unit size and alignment; how `volatile` bit-fields are accessed (ABI territory).

Wrong even with matching layout: each field assignment is a read-modify-write of the unit; if `irq_flag` reads 1 at that moment, writing back the unit writes 1 to it and **clears a pending interrupt**. Two assignments are two read-modify-writes, so the hardware sees an intermediate state (enabled with the old prescaler, depending on order). The access width might not be 32 bits. The reserved bits between fields are not described at all.

Replacement, assuming `enable` is bit 0, `prescale` bits 1 to 8, `irq_flag` bit 9:

```c
uint32_t v = *reg;                       /* reg: volatile uint32_t * */
v &= ~(PRESCALE_MSK | IRQ_FLAG_MSK);     /* write 0 to the W1C bit: no effect */
v |= (99u << PRESCALE_POS) | ENABLE_MSK;
*reg = v;                                /* one store */
```

It is still a read-modify-write, so it needs protection if an interrupt also writes the register.

## 11. Opaque without a heap

`ex11_gate.h` exports a union of a `uint32_t` (alignment) and a byte array (size). The caller can declare it statically, on the stack or inside another struct, but sees no members. `ex11_gate.c` checks size and alignment with `_Static_assert`, so growing `struct gate` breaks the build instead of memory.

The lean: the storage object's declared type is the union, and the implementation then accesses it as `struct gate`. Declared objects keep their declared type as effective type (C11 §6.5), so this is formally undefined, although it is widespread (static creation APIs in RTOSes rely on equivalents) and benign while the caller never reads the storage through the union and the compiler cannot see across translation units; link-time optimization weakens the latter. Strictly conforming alternatives: keep a static pool inside the `.c` file (as `movavg.c` does), allocate with `malloc` (which yields memory with no declared type), or give up opacity and declare the struct in the header as "private by convention".

## 12. Which one faults?

| Code | M0 | M4, trap off | M4, trap on |
|---|---|---|---|
| cast to `uint64_t *` | faults (word loads at odd address) | faults: compiles to `LDRD` at `-O2` | faults |
| `memcpy` | works (library call, byte-safe) | works: two unaligned `LDR` | **faults**: those `LDR`s now trap |
| packed member | works: byte loads | works: one unaligned `LDR` | **faults** |
| `bump(q)` | faults | works by luck (`LDR`/`STR`); still undefined in C | faults |

The surprising column is the last. The compiler targets the M4's default of unaligned access allowed. If you set `UNALIGN_TRP` to catch bugs, you must also build everything, libraries included, with `-mno-unaligned-access`; then `memcpy` and packed reads use safe sequences again. Your generated code may differ with compiler version and options, which is why the exercise asks you to look.
