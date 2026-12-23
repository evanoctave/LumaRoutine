---
id: tb-1-03-memory-model-stack-heap-static-lab-notes
title: "Lab reference solution notes — A stack budget you can defend"
type: doc
domain: c
tags: [lab, solutions, stack, watermark, stack-usage]
updated: 2026-12-22
---

# Lab reference solution — notes

Files: `stackgauge.c`, `stackbudget.c`, and a three-line `Makefile` that reuses the lab's
Makefile, headers and tests with `SRC_DIR` pointing here.

```sh
cd solutions/lab
make test            # LAB TESTS PASSED (13 + 17 tests)
make test CC=clang
make test SAN=1
make su
```

Verified: gcc 13.3 and clang 18.1, Linux x86-64, with and without `SAN=1`. Not built on
macOS.

This is one solution, not the solution. Yours is correct if the tests pass, the
constraints A6/B4 hold and you can answer B5.

## Part A — design decisions

- **Scan from the bottom.** `sg_headroom` counts paint bytes upward from `lo`; the
  high-water mark is `size` minus that. Scanning down from the top and stopping at the
  first paint byte is the natural first attempt and is wrong: a frame is not written
  densely. An uninitialised buffer, alignment padding, or a saved-register slot that was
  reserved but not used all keep their paint while the stack pointer goes far past them.
  The only bytes guaranteed to be untouched are those below the deepest write.
- **`uintptr_t` for the stack pointer.** `sp` may lie outside the region (that is the
  point of the clamp cases), and relational operators on pointers into different objects
  are undefined. The solution converts `sp` and `lo` to `uintptr_t` once, derives a byte
  count, clamps the count, and from then on only indexes `lo[i]` with `i < size`.
- **`sg_high_water` is defined through `sg_headroom`**, not the reverse, so there is one
  loop to get right.
- **`sg_check` tests for zero first.** Zero headroom means the lowest byte was written:
  the stack reached the end of its region and may have gone beyond it. That is reported
  as `SG_OVERFLOW` even when the requested margin is 0.

## Part B — design decisions

- **The parser is three explicit field scans.** Name: after the last `:` before the first
  TAB. Number: digits only, with the overflow test done *before* multiplying
  (`value > (UINT32_MAX - digit) / 10`), so that the arithmetic itself never wraps.
  Qualifier: compared with its exact length, so `"statix"`, `"static junk"` and a bare
  prefix are all rejected. A too-small name buffer is reported as `SB_ERR_ARG` only after
  the line has been shown to be well formed, so that a malformed line is always
  `SB_ERR_PARSE`.
- **`sb_worst_case` is iterative.** The textbook approach is a depth-first search with
  three colours (unvisited, in progress, done) that calls itself once per level; a
  function met while "in progress" is a cycle. That is a perfectly good answer to B5:
  an acyclic path visits each function at most once, so the depth is at most
  `SB_MAX_FUNCS` = 32, and the bound is 32 times the frame of the recursive helper.

  The reference solution avoids recursion altogether, because a tool about stack depth
  should have a trivially bounded one:

  1. mark everything reachable from the entry by sweeping the edge list until nothing
     changes;
  2. if a reachable function is `SB_DYNAMIC`, return `SB_ERR_UNBOUNDED`;
  3. repeatedly resolve every reachable function all of whose callees are resolved
     (leaves first), setting `worst = frame + max(worst of callees)`;
  4. if the entry never becomes resolvable, only cycles are left: `SB_ERR_RECURSION`.

  Step 3 is Kahn's topological sort, written as repeated passes instead of a work queue.
  A self-call makes a function wait for itself, so it is never resolved. Cost: at most
  32 passes × 32 functions × 64 edges, about 65,000 simple steps, irrelevant for a
  build-time tool. Note that saturating values cannot be used to *detect* a cycle (a
  cycle of zero-byte frames would never change any value), which is why resolution
  status is tracked separately.
- **Saturation.** `saturating_add` tests `b > UINT32_MAX - a` before adding.

## Part C — reference answers

Numbers are from `make su` with gcc 13.3, `-O1`, x86-64 (the Makefile's flags).

- **C1.** `sb_worst_case` 288 bytes, calling `find` 48 bytes (`saturating_add` was
  inlined and has no line): 288 + 48 = **336 bytes**, a constant, independent of the
  graph. A recursive depth-first solution with a helper frame of, say, 64 bytes would be
  about 32 × 64 = 2,048 bytes plus the outer frame.
- **C2.** `find` calls `strcmp`. The C library was not compiled with `-fstack-usage` in
  this build, so there is no `.su` line for it; the true figure is 336 plus whatever
  `strcmp` needs (on this platform an assembly routine that uses little or no stack, but
  that is knowledge about the library, not something this build proved). To include
  library code you need `.su` files or documented figures for the library, or a binary
  analysis tool, or you replace the call with your own loop.
- **C3.** Expect different numbers: frame layouts differ between compilers and levels
  (this chapter's `descend()` example is 112 bytes with gcc `-O0` and 88 with clang
  `-O0`). The answer for a build is only valid for that build.
- **C4.** The gauge infers "never written" from "still equals the pattern". A frame that
  happens to store the pattern value at its deepest bytes is indistinguishable from
  unused stack, so the mark is under-reported by exactly those bytes. For a byte pattern
  and uniformly random data the chance per byte is 1/256; for a 32-bit word pattern it is
  $2^{-32}$ per word, about one in 4.3 thousand million, which is why word-wide patterns
  are preferred in startup code. Real data is not uniform, though: avoid patterns that
  are common values (0x00, 0xFF).
- **C5.** The *static* number is wrong: a measurement can under-report but, within the
  painted region, cannot report bytes that were never written. So at least 880 bytes
  were really used and the model that says 760 is missing something. Typical causes: an
  interrupt (exception frame plus handler chain) that the model did not add; a call
  through a function pointer or into a library that has no edge or no `.su` entry; `.su`
  files from a different build configuration than the measured binary. Next: find the
  missing 120 bytes before changing anything (they are exactly the kind of path that
  grows later), then fix the model, and treat 880 of 1,024 as too little margin.
