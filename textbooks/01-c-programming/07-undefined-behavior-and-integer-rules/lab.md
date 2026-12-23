---
id: tb-1-07-undefined-behavior-and-integer-rules-lab
title: "Lab: repair the integer bugs in a telemetry library"
type: lab
domain: c
tags: [c, integer-conversions, ubsan, asan, lab]
difficulty: 3
prerequisites: [tb-1-07-undefined-behavior-and-integer-rules]
next: []
verified: "starter fails 12 of 12 and reference passes 12 of 12 (make test) with gcc 13.3.0 and clang 18.1.3 on Linux x86-64; reference also passes make strict; not run on macOS or arm64"
updated: 2026-12-22
---

# Lab: repair the integer bugs in a telemetry library

**Time:** 1 to 3 hours. **You need:** gcc or clang with AddressSanitizer and UndefinedBehaviorSanitizer, and `make`. No hardware.

## Scenario

You have inherited the helper functions of a telemetry gateway. They compile, the demo traffic on the bench works, and the field reports are strange. `lab/integer_bugs.h` is the specification: each comment states what a function must do for every permitted input. `lab/integer_bugs.c` is the code.

## Setup

```bash
cd lab
make test            # builds with sanitizers, runs 12 tests; all fail at first
make test-midpoint   # one test, with its full report
make strict          # your file, with conversion warnings as errors
```

`CC=clang` selects the other compiler. The Makefile passes `-fsigned-char` so that results do not depend on whether your host's plain `char` is signed.

## Tasks

1. **Before running anything**, read `integer_bugs.c` against the header and write down, for each function, the input you believe breaks it and why. Keep the list; comparing it with reality is the point of the lab.
2. Run `make test`. For each failure classify the defect as (a) undefined behaviour, (b) defined but wrong arithmetic, or (c) dependence on an implementation-defined choice.
3. Fix the functions one at a time, using `make test-<name>`. Read each sanitizer report fully (location, operands, type) before editing.
4. Make `make strict` pass with both gcc and clang, if both are installed. For every cast you add, be able to say why the value fits.

## Acceptance criteria

- [ ] `make test` reports 12 of 12 with `gcc` and with `clang` (or with your one compiler, and say which).
- [ ] `make strict` succeeds.
- [ ] `integer_bugs.h`, `test_lab.c` and the Makefile are unchanged.
- [ ] No function is special-cased for the test's particular values.
- [ ] Your notes record, for at least the functions of kind (b), why no sanitizer reported them.
- [ ] You have added one input of your own for three functions (in a scratch copy of the test file) that would have caught a plausible wrong fix.

## Self-check questions

Answer these without the chapter open.

1. Which failing functions contain only unsigned types in their declarations and are still undefined?
2. Which fix needs no wider type and no extra check, only a different expression?
3. If `size_t` were 32 bits, which tests exercise something a 64-bit host would not notice in production?
4. Which of your fixes would change if the target had 16-bit `int`?

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| The report names a line that looks harmless | Look at the types after promotion, not the declarations |
| `heap-buffer-overflow ... to the left of` a region | A negative or wrapped index |
| A test fails with no sanitizer report | The arithmetic is defined but wrong; print intermediate values |
| `make strict` complains about your fix | The conversion is still implicit; decide whether it can lose information |
| ASan reports `allocation-size-too-big` | You called `malloc` for a size that should have been rejected, or that no test expects to be requested |
| The build cannot find `-lasan` or similar | The sanitizer runtime for that compiler is not installed; try the other compiler |

## Extensions

- Rewrite the overflow checks with `__builtin_add_overflow` and `__builtin_mul_overflow` and compare readability and the generated code (`-S -O2`).
- Cross-compile your file with `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -c` using the `STRICT` flags, and explain any new warning.
- Write a loop that calls `lab_record_in_bounds` with random arguments and compares it with a reference computed in `unsigned __int128` (a GCC and Clang extension, 64-bit hosts).

A reference solution is in `solutions/lab/`. Open it after your own version passes, and compare reasoning, not text.
