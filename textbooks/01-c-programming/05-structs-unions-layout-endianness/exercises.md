---
id: tb-1-05-structs-unions-layout-endianness-exercises
title: "Exercises: structs, unions, layout and endianness"
type: doc
domain: c
tags: [exercises, structs, endianness]
updated: 2026-12-22
---

# Exercises: structs, unions, layout and endianness

Work on paper first where the problem says "predict". Solutions are in `solutions/`.

## 1. Lay it out (★, concept)

For each struct give every member's offset, the size and the alignment, (a) on a 64-bit Linux or macOS host and (b) on Cortex-M4.

```c
struct A { char a; short b; char c; int d; char e; };
struct B { uint8_t tag; uint64_t t; uint8_t n; void *p; };
struct C { struct { uint16_t x; uint8_t y; } in[3]; uint32_t z; uint8_t tail; };
```

Then give the smallest size obtainable for A and B by reordering.

## 2. One word, three views (★, predict-the-output)

```c
union word { uint32_t w; uint16_t h[2]; uint8_t b[4]; };

union word u = {.w = 0x12345678u};
u.b[0] = 0xFF;
u.h[1] = 0xABCD;
printf("w=%08x h0=%04x b3=%02x\n", (unsigned)u.w, (unsigned)u.h[0], (unsigned)u.b[3]);
```

Predict the output on a little-endian machine and on a big-endian machine. State which C rule makes reading `w` here defined.

## 3. Same source, two cores (★★, concept)

A packed struct holds `uint8_t id; uint32_t ticks;`. Code executes `s.ticks++;` where `s` is in SRAM. Describe what the compiler must do on Cortex-M0 and what it may do on Cortex-M4. Is the increment atomic with respect to an interrupt on either? Why does the answer to the first part change if the code instead calls `increment(&s.ticks)`?

## 4. The flash that wore out (★★, debugging)

A device saves its settings only when they change:

```c
struct config { uint8_t node_id; uint32_t period_ms; bool led_on; uint16_t threshold; };

void save_if_changed(const struct config *ram, const struct config *stored)
{
    if (memcmp(ram, stored, sizeof *ram) != 0) {
        flash_write_config(ram);   /* erases a sector */
    }
}
```

Field reports say the sector is erased on almost every call, although users change nothing. `ram` is built member by member in a local variable. Explain the mechanism, fix it, and say what else you would change about how the record is stored.

## 5. Widths the library forgot (★★, implementation)

Write `put_be24`/`get_be24`, `put_le64`/`get_le64` and `get_le_i32` (returning `int32_t`). No pointer casts, no unions, no host-order assumptions, and no undefined or implementation-defined behaviour for any input, including `INT32_MIN`. Test each with literal byte arrays.

## 6. Decode by hand (★★, analysis)

Using the sensor record format of the chapter's worked example, decode this log. Give every field of every record that can be decoded, and the exact status and offset at which decoding stops.

```text
5e 03 11 00 2a 40 ff f6 00 01 51 80 1b 58 aa bb cc 5e 01 0e 01 00 00 00 19 00 00 00 64 00 00
```

## 7. Review this parser (★★★, debugging)

The wire carries `type` (1 byte), `count` (1 byte), then `count` 32-bit big-endian values.

```c
struct samples { uint8_t type; uint8_t count; uint32_t value[]; };

uint32_t sum(const uint8_t *rx, size_t len)
{
    const struct samples *s = (const struct samples *)rx;
    uint32_t total = 0;
    for (int i = 0; i < s->count; i++) {
        total += s->value[i];
    }
    return total;
}
```

List every defect, with a concrete input or platform that exposes each. Then write `parse_samples` that fills a fixed-capacity struct (at most 8 values) and returns an error for bad input.

## 8. Type, length, value (★★★, implementation)

Write an iterator over a buffer of items, each `type` (1 byte), `length` (1 byte), then `length` value bytes. It must distinguish "one item", "cleanly finished" and "malformed", never read out of bounds, never copy the value, and not advance on malformed input. Test a cut header and a cut value.

## 9. A record that outlives its firmware (★★★, design)

Design the flash storage of a configuration containing a node id, a sampling period, an alarm threshold and a 0 to 16 character name. Version 2 of the firmware will add a calibration offset. Specify: the byte format; how version 2 reads a version 1 record; how version 1 behaves on a version 2 record after a downgrade; how you detect erased, torn and corrupted records; and how an update survives power loss at any instant.

## 10. The bit-field register (★★★, analysis)

A colleague proposes:

```c
struct timer_ctrl { uint32_t enable : 1; uint32_t prescale : 8; uint32_t irq_flag : 1; int mode : 2; };
#define TIMER (*(volatile struct timer_ctrl *)0x40000000u)   /* illustrative address */
```

`irq_flag` is cleared by writing 1 to it. Give every reason to reject this, separating what the C standard leaves open from what goes wrong even when the layout happens to match. Write the replacement for "set prescale to 99 and enable, without disturbing anything else".

## 11. Opaque without a heap (★★★★, design and implementation)

Design an opaque hysteresis gate (turns on at or above `high`, off at or below `low`) whose storage is supplied by the caller, who must not see the members. Show how the header states how much storage is needed, how the implementation proves at compile time that it is enough and aligned, and explain any place where your design leans on behaviour the C standard does not strictly grant.

## 12. Which one faults? (★★★★, analysis)

`p` points one byte past a word boundary in SRAM.

```c
uint64_t a = *(const uint64_t *)(const void *)p;
uint64_t b; memcpy(&b, p, sizeof b);
uint32_t c = ((const struct __attribute__((packed)) { uint32_t v; } *)(const void *)p)->v;
void bump(uint32_t *q) { *q += 1; }      /* separate file; called as bump((uint32_t *)(void *)p) */
```

For each of the four, say what happens on Cortex-M0, on Cortex-M4 with `CCR.UNALIGN_TRP` clear, and with it set, when compiled with the toolchain's default options for that core. Compile them with `arm-none-eabi-gcc -O2 -S` and check your reasoning against the instructions.
