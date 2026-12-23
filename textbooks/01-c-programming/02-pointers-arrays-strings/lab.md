---
id: tb-1-02-pointers-arrays-strings-lab
title: "Lab 1.02 — strkit: four string primitives with explicit lengths"
type: lab
domain: c
tags: [pointers, strings, parsing, argv, sanitizers, lab]
difficulty: 3
prerequisites: [tb-1-02-pointers-arrays-strings]
updated: 2026-12-22
---

# Lab 1.02 — `strkit`: four string primitives with explicit lengths

**Time:** 2–3 hours · **Platform:** host (Linux or macOS), gcc or clang · **Chapter:**
[1.02 — Pointers, arrays and strings](README.md)

## Goal

Every firmware project grows a small file of string helpers, usually the first time someone has
to read a command typed into a serial console. In this lab you write that file properly: four
functions whose interfaces carry every length explicitly, that never read or write one byte
outside what they were given, and that report every failure.

You are given the header (the specification), an empty implementation and a complete test
suite. You write the implementation. Nothing here is specific to any of your projects; the point
is the discipline, which you will reuse in all of them.

## What you start with

```text
lab/
  strkit.h              the specification — read it first, do not change it
  strkit.c              skeleton: four stubs marked TODO(lab)
  tests/test_strkit.c   29 acceptance tests — do not change them
  Makefile              make, make test, make SAN=1 test, make CC=clang test, make clean
```

The tests use the repository's single-header framework
`reusable-libraries/c/test-framework/utest.h`; the Makefile finds it by relative path, so build
inside the repository (or pass `UTEST=/path/to/test-framework`).

## Setup

```sh
cd textbooks/01-c-programming/02-pointers-arrays-strings/lab
make test
```

Expected on the untouched skeleton: it compiles without warnings, most tests print `FAIL`, the
summary line reads `29 tests, 133 checks, 102 failed checks, 27 failed tests`, and `make` exits
with an error.
(Two tests pass by accident because a stub's fixed return value happens to be the right answer.)
If it does not compile, fix your toolchain before going further.

Use the plain build until `sk_copy` works. With `SAN=1` the untouched skeleton stops at the first
test with a sanitizer report instead of a summary: the stub leaves the destination buffer
unterminated, and the failing check then prints it as a string. That report is itself a small
demonstration of the chapter's subject.

## Requirements

The authoritative statement of each function's behaviour is its comment in `strkit.h`. In
summary:

| Function | What it does |
|---|---|
| `sk_copy` | Copies a string into a sized buffer, always terminates, never pads, and returns the source length so the caller can detect truncation. |
| `sk_parse_u32` | Converts `len` characters (not terminated) of decimal or `0x` hexadecimal text to `uint32_t`, rejecting empty text, stray characters and values above `UINT32_MAX`. |
| `sk_lookup` | Finds which string in a table of `const char *` is exactly equal to `len` given characters. |
| `sk_split_args` | Splits a writable command line in place into an `argv`-style array of pointers, with double-quote grouping, ending the array with `NULL`. |

Constraints on your implementation:

1. **No allocation.** No `malloc`, no variable-length arrays.
2. **Restricted library.** From `<string.h>` you may use only `memcpy`, `memcmp`, `memchr` and
   `strlen`. You may not use `strtol`, `strtoul`, `sscanf`, `atoi`, `strtok`, `strncpy`,
   `strcpy`, `strcat`, or anything from `<ctype.h>`.
3. **Exact bounds.** A function given `(pointer, len)` reads `pointer[0]` … `pointer[len - 1]`
   and nothing else. A function given `(buffer, size)` writes at most `size` bytes. `argv` is
   written only at indices `0` … `argv_cap - 1`.
4. **No overflow anywhere.** `sk_parse_u32` must reject out-of-range values for arbitrarily
   long digit strings. An accumulator that is checked only once, after the loop, is wrong
   however wide its type is (a test feeds it 26 digits). Aim for a solution that uses nothing
   wider than `uint32_t`: on a small microcontroller a wider type may not be affordable, and the
   technique is the one you need when parsing into the widest type there is.
5. **Failure is clean.** A function that reports an error has not written through its output
   pointers, except where the header says what it stores on failure.
6. **Warnings are errors.** The code must compile with the Makefile's flags
   (`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes`) under both gcc
   and clang. Do not silence a warning with a cast until you can say why the cast is correct.

## Tasks

Work in this order; each function is independent, so you can run the tests after each.

1. **`sk_copy`.** Before coding, write down the three cases (fits, exact fit, too long) for
   `dst_size == 8` with the index of every byte you will write.
2. **`sk_lookup`.** Decide what "equal" means for a terminated string and an unterminated
   `(pointer, len)` pair, and which comparison must come first so that neither side is overread.
3. **`sk_parse_u32`.** Write the overflow condition as an inequality on paper first. You need
   "would `acc * base + digit` exceed the maximum?" expressed without computing `acc * base + digit`.
4. **`sk_split_args`.** Draw the line buffer as a row of boxes with two positions: where you are
   reading and where you are writing. Work the example `a"b c"d  x` through by hand, box by box,
   including where each terminator is written. Identify the invariant that relates the two
   positions and why it guarantees you never destroy a character you have not read yet. Only
   then write code.
5. **Write one more test of your own** for each function, for a case you think the supplied
   tests do not cover, in a separate file of your own (leave `tests/test_strkit.c` unchanged).
   If you cannot think of one, mutate your implementation (change a `<` to `<=`, drop a check)
   and see whether a supplied test fails; a mutation that survives shows you where a test is
   missing.

## Self-check (acceptance criteria)

The lab is complete when **all** of the following hold:

```sh
make clean && make test                  # 29 tests, 0 failed checks
make clean && make SAN=1 test            # same, no sanitizer report
make clean && make CC=clang test         # same with the other compiler
make clean && make CC=clang SAN=1 test
```

- Each command ends with `29 tests, 190 checks, 0 failed checks, 0 failed tests` and exit
  status 0.
- No `TODO(lab)` remains in `strkit.c`.
- `grep -nE 'strtol|strtoul|sscanf|atoi|strtok|strncpy|strcpy|strcat|ctype|malloc' strkit.c`
  prints nothing.
- You can explain, without looking at the code, (a) why `sk_copy` returns the source length
  rather than the number of bytes copied, (b) why your overflow test in `sk_parse_u32` cannot
  itself overflow, and (c) why `sk_split_args` can compact the line in place.

The sanitizer run is not optional. Several tests place the input at the very end of an array, so
that a one-byte overread is harmless-looking in a normal build and an AddressSanitizer report in
the `SAN=1` build. A solution that passes only without `SAN=1` is not finished.

On macOS, Apple clang supports both sanitizers; `CC=gcc` there is usually an alias for clang,
which is fine.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| `utest.h: No such file or directory` | You copied `lab/` out of the repository. Pass `UTEST=<repo>/reusable-libraries/c/test-framework` to `make`. |
| `error: conversion from 'int' to 'char' may change value [-Werror=conversion]` | Arithmetic on `char` is done in `int`. Decide what range the value has, then convert explicitly where you can justify it. |
| `error: comparison of integer expressions of different signedness` | You mixed `int` and `size_t`. Indices and lengths are `size_t` throughout. |
| Tests pass, `SAN=1` reports `stack-buffer-overflow … READ of size 1` | You read `s[len]`, or `s[1]` when `len` is 1. Check the length before every index, in that order: `&&` evaluates left to right and stops early. |
| `SAN=1` reports a `WRITE` in `sk_split_args` | You wrote a terminator past the original terminator, or stored `argv[argv_cap]`. |
| `parse_limits` fails only for the 26-digit input | Your accumulator wrapped before you checked it. The range check belongs inside the loop, on every digit. |
| `split_quoted_and_unquoted_text_join` fails | You treat a quote as starting a new argument. A quote only switches the "blanks separate" rule off and on. |
| `split_empty_quotes_make_an_empty_argument` fails | You decide "an argument exists" by "a character was written". An argument starts when a non-blank character is *read*, even if it is a quote. |
| A test fails and you cannot see why | Run `gdb build/test_strkit`, set a breakpoint on the failing test's function name, and step. Debugging tools are covered in chapter 3.09. |

## Extensions

Optional, in increasing difficulty. None is needed for the acceptance criteria; if you add
behaviour, add tests in your own test file.

1. **Backslash escapes.** Inside double quotes, let `\"` produce a quote and `\\` a backslash.
   Decide and document what a backslash before any other character means and what a trailing
   backslash is.
2. **`sk_parse_i32`.** Signed parsing with an optional leading `-`. The interesting case is
   `-2147483648`, whose magnitude does not fit in `int32_t`.
3. **Non-destructive splitting.** Write a variant that does not modify the line and returns
   `(pointer, length)` pairs instead. What can it no longer do that the in-place version could,
   and why?
4. **Fuzz it.** Write a loop that feeds `sk_split_args` every string of length ≤ 6 over the
   alphabet `{a, space, quote}` (there are 1,093 of them), under `SAN=1`, checking the
   documented postconditions for each. This is exhaustive testing of a small input space, the
   poor man's fuzzer, and it finds boundary bugs unit tests miss.
5. **Measure it.** Compile `strkit.c` for a Cortex-M4 with
   `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os -c` and inspect the result with
   `arm-none-eabi-size`. How many bytes of flash does each function cost? (Compile-only; nothing
   here needs hardware.)

## Reference solution

A reference implementation and notes are in `solutions/lab/` (`strkit.c`, `NOTES.md`). Compare
only after your own version meets the acceptance criteria: there are several correct structures
for `sk_split_args`, and the value of the lab is in finding yours.
