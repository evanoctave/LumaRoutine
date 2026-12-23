---
id: tb-1-02-pointers-arrays-strings-lab-notes
title: "Lab 1.02 — reference solution notes"
type: doc
domain: c
tags: [pointers, strings, lab, solutions]
updated: 2026-12-22
---

# Lab 1.02 — notes on the reference solution

`strkit.c` in this directory is one correct implementation. `make test` here builds it against
the lab's own header and tests (`../../lab/strkit.h`, `../../lab/tests/test_strkit.c`).

**Verified** (gcc 13.3 and clang 18.1, Linux x86-64): `make test`, `make SAN=1 test`,
`make CC=clang test`, `make CC=clang SAN=1 test` each end with
`29 tests, 190 checks, 0 failed checks, 0 failed tests`. The unmodified skeleton in `lab/` fails
27 of the 29 tests. Not built on macOS.

## `sk_copy`

```c
size_t n = (src_len < dst_size) ? src_len : dst_size - 1;
memcpy(dst, src, n);
dst[n] = '\0';
```

One line decides everything: if the source fits (`src_len < dst_size`, strictly, because the
terminator needs a byte) copy all of it, otherwise copy `dst_size - 1` characters. The exact-fit
test (`"1234567"` into 8 bytes) and the one-over test (`"12345678"`) sit on either side of that
`<`.

Why return `strlen(src)` instead of the count copied: the caller already knows `dst_size`, so
"truncated?" is `ret >= dst_size`, and "how big a buffer would I have needed?" is `ret + 1`.
Returning the count copied would make a truncated result indistinguishable from an exact fit.
This is the `strlcpy` contract. Its known cost is that it must read all of `src` even when only
a few bytes are copied, so `src` really must be terminated.

`dst_size - 1` is evaluated only inside `if (dst_size > 0)`; on a `size_t` zero it would wrap to
`SIZE_MAX`.

## `sk_parse_u32`

The overflow test. We want to know whether `acc * base + d > UINT32_MAX` without computing the
left side. Rearranging over the integers:

$$acc \cdot base + d > MAX \iff acc > \left\lfloor \frac{MAX - d}{base} \right\rfloor$$

(`MAX - d` cannot underflow because `d < base <= 16`; integer division rounds down, which is the
direction that keeps the equivalence exact.) Worked numbers for decimal, with
`MAX = 4294967295`:

- `acc = 429496729`, `d = 5`: limit is `(4294967295 - 5) / 10 = 429496729`; `acc > limit` is
  false, so `4294967295` is accepted.
- `acc = 429496729`, `d = 6`: limit is `(4294967295 - 6) / 10 = 429496728`; `acc > limit` is
  true, so `4294967296` is rejected.

Because the check runs on every digit, `acc` never exceeds `UINT32_MAX` and the function works
for digit strings of any length without a wider type.

Prefix detection: `len >= 2` is tested *before* `s[1]` is read. Swapping the operands of that
`&&` is the classic overread; the tests catch it only under `SAN=1`, because the byte after a
one-character input is readable stack memory in a normal build.

`i == len` after the optional prefix covers both "empty" cases with one test.

The digit classifier uses explicit ranges, not `<ctype.h>` and not a lookup string. It returns
`-1` for anything else, including the NUL byte, which is how the embedded-NUL test is rejected
with no special case.

## `sk_lookup`

Equality between a terminated string `t` and an unterminated `(s, len)`:

```c
strlen(t) == len && memcmp(t, s, len) == 0
```

The length comparison must come first. `memcmp` alone accepts any `s` that is a prefix of `t`
(`"o"` for `"on"`) — and would read `len` bytes of `t` even if `t` is shorter, an overread of the
table entry. `strncmp(t, s, len) == 0` alone has the first problem too. The `len == 0` guard
avoids calling `memcmp` with a null `s`, which is undefined even for a zero length.

`strlen` on every entry on every lookup is fine for a command table of a dozen words. For a
large table you would store the lengths beside the pointers (a struct of `const char *` and
`size_t`), turning the table into the same (pointer, length) representation as the query.

## `sk_split_args`

Two cursors over one buffer: `r` reads the original text, `w` writes the arguments.

```text
index      0  1  2  3  4  5  6  7  8  9  10
input      a  "  b  _  c  "  d  _  _  x  \0        (_ is a space)
output     a  b  _  c  d  \0 x  \0 _  x  \0
           ^argv[0]          ^argv[1]
```

Reading `a " b _ c " d` (indices 0-6) writes `a b _ c d` to indices 0-4; the two quotes were
read and not written, so `w` is now two behind `r`. The blank at index 7 ends the argument and
its terminator goes to index 5. The second argument starts at `w` (index 6), `x` is copied down
from index 9, and its terminator lands on index 7. Indices 8-10 keep their old contents; nobody
points there.

**Invariant: `w <= r`.** Each step reads one character and writes at most one, and quote
characters are read but not written, so `w` can only fall behind. A write therefore never lands
on a character that has not been read yet, which is the whole justification for doing this in
place. Two points need care:

- The character at `r` is copied into a local (`char c = *r;`) before anything is written,
  because when no quote has been removed yet `w == r` and the write would be to the same byte.
- The terminator for an argument is written after the blank that ended it has been consumed (so
  `w < r`), or when `r` is at the original terminator (so writing `'\0'` at `w <= r` changes
  nothing that is still needed). In neither case is a byte beyond the original terminator
  touched.

An argument *starts* when a non-blank character is read, quote included: that is why `""` yields
an empty argument, with `argv[i]` pointing at a terminator. The quote state is a single `bool`
flipped by each quote; "quoted and unquoted text join" falls out of not treating a quote as a
separator.

Capacity: an argument may be stored only if a slot remains for the final `NULL`, hence
`count + 1 >= argv_cap` is "too many". With `argv_cap == 1` no argument fits and an empty line is
still fine.

Error paths set `count = 0`, then the common exit stores `argv[0] = NULL` and `*argc = 0`. Having
one exit keeps the postconditions in one place.

## Alternatives you may have written

- **A state machine** with states `BETWEEN`, `IN_WORD`, `IN_QUOTES` and one `switch` per
  character. Equally good, and the natural shape once escapes are added (extension 1). Chapter
  1.09 develops that style.
- **No compaction**: an implementation that only handles a quote at the very start of an
  argument can leave the text in place and overwrite the closing quote with the terminator. It
  fails `split_quoted_and_unquoted_text_join`.
- **`uint64_t` accumulator** in `sk_parse_u32` with `if (acc > UINT32_MAX)` inside the loop. It
  is correct, since the check on every digit keeps `acc` far below the 64-bit limit. It is also a
  technique that stops working the day you need `sk_parse_u64`.
