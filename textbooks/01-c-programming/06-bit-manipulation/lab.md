---
id: tb-1-06-bit-manipulation-lab
title: "Lab: bit utilities and a register-field packer"
type: lab
domain: c
tags: [bits, registers, serialisation]
difficulty: 3
status: draft
prerequisites: [tb-1-06-bit-manipulation]
next: []
verified: "reference solution passes and skeleton fails `make test` with gcc 13 and clang 18 on Linux x86-64, reference also with SAN=1; not run on macOS or hardware"
updated: 2026-12-22
---

# Lab 1.06 — Bit utilities and a register-field packer

**Time:** 2 to 3 hours. **Hardware:** none.

Drivers and protocol code are built from a few bit operations that must be right for every input.
You implement them against a fixed interface, with tests that compare your code to slow reference
models and probe the boundaries.

## Setup

```sh
cd lab
make test          # builds; every group prints FAIL on the untouched skeleton
```

You need a C11 compiler and `make`. Edit only `lab/bitlab.c`. The contracts are the comments in
`lab/bitlab.h`; read them all before writing code. Do not copy from `examples/` or open
`solutions/lab/` until you are done.

## Tasks

**A. Utilities.** `bl_longest_run`, `bl_highest_set` (no builtins), `bl_swap_nibbles`,
`bl_is_contiguous_mask`, `bl_sign_extend`.

**B. Register-field packer.** `bl_layout_check`, `bl_pack`, `bl_unpack` over a table of field
descriptions, and `bl_rmw_value` for a register that mixes ordinary bits with write-1-to-clear flags.

**C. Bit writer.** `bl_bw_put`: append values of 1 to 32 bits, most significant bit first, to a byte
buffer.

Before coding B, write down on paper the range of a signed field of width 1, 8 and 32. Before coding
C, draw the bytes produced by writing 3 bits `101` and then 9 bits of ones.

## Acceptance criteria

1. `make test` reports `0 failed checks`.
2. `make SAN=1 test` also passes with no sanitizer report.
3. `make CC=clang test` passes, if Clang is installed.
4. No warnings (the Makefile uses `-Werror`), no change to `bitlab.h` or `test_bitlab.c`.
5. No shift whose count can reach the width of its operand, and no signed overflow, **for any
   argument**, including ones the tests do not try. Be ready to point at each shift and state its
   count range.
6. `bl_pack` and `bl_bw_put` are all-or-nothing: a failed call changes nothing.

## Self-check

After the tests pass, answer in your own words (a few sentences each):

* Why can `bl_layout_check` not simply test `pos + width <= 32`?
* In `bl_rmw_value`, why is it correct to write 0 to a pending flag you did not handle?
* Which of your functions would be unsafe to call on a shared register from both an interrupt and
  the main loop, and why does computing a value rather than writing the register not fix that?
* Add one test of your own that fails for a plausible wrong implementation; introduce that bug and
  confirm the test catches it.

## Troubleshooting

| Symptom | Where to look |
|---|---|
| UBSan: `shift exponent 32 is too large` | a mask or loop at width 32 |
| Layout tests fail only on huge `pos` or `width` | unsigned wrap-around in your comparison |
| Signed fields unpack as large positive numbers | missing sign extension, or extension before masking |
| `word` changed after `BL_ERR_RANGE` | you wrote fields before validating all values |
| Bit writer correct only on the first use of a buffer | old bytes are not cleared before OR-ing |
| `-Wconversion` errors on `uint8_t` arithmetic | the operands are `int`; cast the final result deliberately |

Debug a failing check with the printed line number: open `test_bitlab.c`, reproduce the call in
`gdb build/test_bitlab`, and print values with `p/x` and `p/t`.

## Extensions

* Write `bl_bitreader` to mirror the writer and round-trip random field sequences.
* Make `bl_bw_put` copy whole bytes where possible; keep the tests passing and measure the gain.
* Generate a field table and accessor functions for a register of your choice from the CMSIS header,
  and compare the Cortex-M4 assembly of your generic packer with a hand-written shift-and-mask.
