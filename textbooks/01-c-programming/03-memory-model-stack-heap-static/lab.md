---
id: tb-1-03-memory-model-stack-heap-static-lab
title: "Lab — A stack budget you can defend"
type: lab
domain: c
tags: [lab, stack, watermark, stack-usage, call-graph]
difficulty: 3
prerequisites: [tb-1-03-memory-model-stack-heap-static]
verified: "skeleton builds and FAILS make test (29 of 30 tests fail); reference solution in solutions/lab PASSES make test; both with gcc 13.3 and clang 18.1 on Linux x86-64, solution also with SAN=1; not built on macOS"
updated: 2026-12-22
---

# Lab — A stack budget you can defend

**Time:** 2–3 hours. **Platform:** host (Linux or macOS), C11, no hardware.

Firmware engineers are regularly asked "how big does this stack need to be, and how do you
know?". The two honest sources of an answer are a *measurement* (paint the stack, read the
high-water mark) and a *calculation* (frame sizes from the compiler, summed along the
heaviest call path). In this lab you build both instruments as small, heap-free C modules,
and then check them against each other using real compiler output.

Nothing here is specific to one microcontroller. Both modules work on memory and data that
the caller hands in, which is why they can be tested on your laptop and later dropped into
a firmware project unchanged.

## What you are given

```
lab/
  stackgauge.h     contract for Part A   (do not edit)
  stackgauge.c     skeleton: stubs with TODO(lab) markers   <- you write this
  test_gauge.c     acceptance tests for Part A              (do not edit)
  stackbudget.h    contract for Part B   (do not edit)
  stackbudget.c    skeleton: stubs with TODO(lab) markers   <- you write this
  test_budget.c    acceptance tests for Part B              (do not edit)
  Makefile         make, make test, make su, make clean; CC=clang, SAN=1
```

The tests use the repository's single-header framework,
`reusable-libraries/c/test-framework/utest.h`; the Makefile already points at it.

## Setup

```sh
cd textbooks/01-c-programming/03-memory-model-stack-heap-static/lab
make test
```

The skeleton compiles without warnings and **29 of the 30 tests fail** (one test checks
only that invalid arguments are rejected, which the stubs happen to do); the last lines
are `LAB TESTS FAILED` and a non-zero exit status from `make`. That is your starting
point.

Read both headers completely before writing code. They are the specification: every
return value and every edge case that the tests check is stated there.

## Part A — the stack gauge (about 45 minutes)

Implement `stackgauge.c` so that it satisfies `stackgauge.h`.

Requirements:

- **A1.** `sg_init` validates its arguments exactly as documented and never writes to the
  region or, on failure, to `*s`.
- **A2.** `sg_paint` fills only the *free* part of the region, `[lo, sp)`. Bytes at or
  above `sp` belong to live frames and must be left untouched. `sp` values outside the
  region are clamped as documented. No byte outside `[lo, lo + size)` is ever written.
- **A3.** `sg_high_water` reports the deepest use since painting, as defined in the
  header. It must give the right answer when a deep frame wrote only *some* of its bytes.
- **A4.** `sg_headroom` and `sg_check` follow from A3 as documented.
- **A5.** No undefined behaviour: `sp` is a stack-pointer value that may point outside
  the region, so decide carefully how you compare it with `lo`.
- **A6.** No heap, no file-scope or static-local variables, no VLAs.

Acceptance: all 13 tests of `test_gauge` pass, with `CC=gcc`, `CC=clang` and `SAN=1`.

## Part B — the stack budget calculator (about 90 minutes)

Implement `stackbudget.c` so that it satisfies `stackbudget.h`.

Requirements:

- **B1.** `sb_parse_su_line` accepts the gcc and clang layouts of a `-fstack-usage` line
  and rejects everything else, including numbers that do not fit in `uint32_t`. Do not
  use `sscanf`, `strtoul` or `atoi` for the number: decide for yourself what happens on
  every character, including overflow.
- **B2.** `sb_add_function` and `sb_add_call` maintain the fixed-capacity tables in
  `sb_graph_t`, with the documented error codes, and leave the graph unchanged on error.
  A repeated call edge is stored once.
- **B3.** `sb_worst_case` returns the heaviest path sum from an entry function, considers
  only functions reachable from it, reports reachable call cycles and reachable
  unbounded frames with the documented codes, saturates instead of wrapping, and writes
  the result only on success.
- **B4.** No heap, no file-scope or static-local variables, no VLAs.
- **B5.** Your implementation's own stack use must have a bound **that you can state in
  bytes** for a given compiler. If `sb_worst_case` is recursive, the recursion depth
  must be provably limited and you must say by what.

Acceptance: all 17 tests of `test_budget` pass, with `CC=gcc`, `CC=clang` and `SAN=1`.
The last test parses the real `.su` lines that `arm-none-eabi-gcc` produced for this
chapter's microcontroller demo and expects 72 bytes, the value the demo's stack watermark
measured on the running program.

## Part C — use your own tools on your own code (about 30 minutes)

Write the answers in a file `lab/REPORT.md` (it is yours; nothing checks it
automatically).

- **C1.** Run `make su`. From the `.su` lines of your `stackbudget.c`, compute by hand
  the worst-case stack depth of a call to `sb_worst_case`, including the helpers it
  calls. If it recurses, use the maximum depth from B5. State the number, the compiler
  and the optimisation level.
- **C2.** Which standard-library functions does that path call, and why does your number
  not include them? What would you need in order to include them?
- **C3.** Rebuild with `CC=clang` (or with `-O0` by editing `CFLAGS` temporarily) and
  repeat C1. By how much does the answer change? What does that tell you about copying a
  stack size from one build configuration to another?
- **C4.** `test_gauge.c` contains the test
  `high_water_underestimates_when_data_equals_paint`. Explain in your own words why the
  technique has this limit, and estimate the probability that a *word*-wide pattern such
  as `0xDEADBEEF` produces the same error by chance for one word of random data.
- **C5.** Your gauge reports a high-water mark of 880 bytes on a 1,024-byte task stack
  after an hour of testing, and your budget tool computes a worst case of 760 bytes for
  the same task. Which number is wrong, what are two possible causes, and what do you do
  next?

## Self-check

```sh
make test                 # both test programs; ends with LAB TESTS PASSED
make clean && make test CC=clang
make clean && make test SAN=1
make su                   # needed for Part C
```

You are done when all three `make test` variants pass and `REPORT.md` answers C1–C5 with
numbers. Compare with `solutions/lab/` only after that.

## Troubleshooting

- **`utest.h: No such file or directory`.** You are building outside the repository tree
  or moved the lab directory. Pass the path explicitly:
  `make test UTEST=/path/to/reusable-libraries/c/test-framework`.
- **`high_water_sees_past_unwritten_gaps` fails with 16 instead of 200.** You are
  scanning from the wrong end. Re-read section 8.3 of the chapter and ask which bytes of
  a deep frame are guaranteed to have been written.
- **`paint_clamps_sp_to_the_region` fails or the guard check fails.** Work out, on paper,
  the number of bytes to paint for `sp < lo`, `sp == lo`, `lo < sp < lo + size` and
  `sp > lo + size` before writing the loop.
- **`-Wconversion` errors.** The lab builds with the stricter library flags from the
  repository conventions. Each one marks a place where a value is silently narrowed or
  changes signedness; add the cast only after you have convinced yourself the value
  fits.
- **`parse_rejects_malformed_lines` prints `case N ... returned 0`.** The test prints the
  index and text of each line you accepted but should not have. The usual culprits are a
  number parser that stops at the first non-digit and calls it success, and a qualifier
  comparison that checks only a prefix.
- **`worst_case_detects_recursion` hangs or crashes.** Your traversal follows a cycle
  forever. A function that is *currently being visited* must be distinguishable from one
  that is finished and from one not yet seen.
- **`worst_case_handles_shared_callees` reports recursion.** Two callers reaching the
  same callee is not a cycle; see the previous point.
- **A test passes normally and fails with `SAN=1`.** Read the sanitizer report first: it
  names the line that read or wrote out of bounds. This is the tool doing its job.

## Extensions

1. **Measure a real stack.** Run a workload on a thread whose stack you supply
   (`pthread_attr_setstack`), paint that region with your gauge before the thread
   starts, and read the high-water mark after it joins. Compare with the `.su` sum for
   the same call chain. Find out what alignment and minimum size your platform requires
   for the region, and what AddressSanitizer does to the measurement.
2. **Interrupt budget.** Add a function that combines the worst case of a main entry
   point with a list of handler entry points and their priorities, using the formula in
   section 8.1 of the chapter, including the exception frame.
3. **Read whole files.** Add a small command-line front end that reads one or more `.su`
   files and a text file of `caller callee` pairs, and prints the worst case per entry
   point and the path that produces it.
4. **Report the path.** Extend `sb_worst_case` (in a new function, keeping the contract
   of the old one) to return the names of the functions on the heaviest path, without
   using the heap.
5. **Word-wide paint.** Write a variant of the gauge that paints and scans 32-bit words,
   as startup code on a Cortex-M would. What must be true of `lo` and `size`? Which is
   faster, and does it matter?
6. **Port it.** When you have a board (or QEMU), call your gauge from a bare-metal
   program using the linker-script symbols for the stack region, as
   `examples/mcu/main.c` does with its own minimal version.
