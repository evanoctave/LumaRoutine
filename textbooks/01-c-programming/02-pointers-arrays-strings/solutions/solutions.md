---
id: tb-1-02-pointers-arrays-strings-solutions
title: "Solutions — Pointers, arrays and strings"
type: doc
domain: c
tags: [pointers, arrays, strings, solutions]
updated: 2026-12-22
---

# 1.02 — Pointers, arrays and strings: worked solutions

Solutions to the exercises of chapter 1.02. Read a solution only after committing to your own
answer; the reasoning is the point, not the final line.

Source files in this directory are built and run by `make test` (also `make SAN=1 test`,
`make CC=clang test`). Every program printed PASS under gcc 13.3 and clang 18.1 on Linux x86-64,
with and without `-fsanitize=address,undefined`, when this file was written.

| File | Exercise |
|---|---|
| `ex02_predict.c` | 2 |
| `ex04_declarations.c` | 4 |
| `ex05_log_path.c` | 5 |
| `ex06_memmove.c` | 6 |
| `ex07_hex_encode.c` | 7 |
| `ex10_parse_hms.c` | 10 |
| `ex12_average.c` | 12 |
| `lab/` | reference solution of the lab (see `lab/NOTES.md`) |

---

## Exercise 1 — What is that expression?

`a` is at `0x2000_0000`; elements are 4 bytes, so `a[i]` is at `0x2000_0000 + 4i`; the whole
array is 20 bytes (`0x14`).

| # | Expression | Type | Value | Why |
|---|---|---|---|---|
| a | `a` | `int32_t *` | `0x2000_0000` | decay to `&a[0]` |
| b | `&a` | `int32_t (*)[5]` | `0x2000_0000` | `&` is an exception to decay: pointer to the whole array |
| c | `*a` | `int32_t` | 10 | `*(a + 0)` |
| d | `a + 3` | `int32_t *` | `0x2000_000C` | 3 · 4 = 12 bytes |
| e | `&a + 1` | `int32_t (*)[5]` | `0x2000_0014` | one whole array (20 bytes) further; a valid one-past pointer |
| f | `sizeof a` | `size_t` | 20 | `sizeof` is an exception to decay |
| g | `sizeof p` | `size_t` | 4 | a pointer on Cortex-M4 |
| h | `sizeof *q` | `size_t` | 20 | `*q` has type `int32_t[5]`; `sizeof` does not evaluate its operand |
| i | `p[2]` | `int32_t` | 40 | `*(p + 2)` = `a[3]` |
| j | `*(p - 1)` | `int32_t` | 10 | `p - 1` is `a + 0`, still inside the array |
| k | `(*q)[4]` | `int32_t` | 50 | `*q` is the array `a` |
| l | `*q + 1` | `int32_t *` | `0x2000_0004` | `*q` is the array, which decays to `&a[0]`; plus one element |
| m | `q + 1` | `int32_t (*)[5]` | `0x2000_0014` | same as (e) |
| n | `&a[5] - p` | `ptrdiff_t` | 4 | `&a[5]` is the one-past pointer `a + 5` (allowed: `&*(a+5)` is not a dereference, C11 §6.5.3.2p3); `(a + 5) - (a + 1)` |
| o | `a[5]` | `int32_t` | undefined | dereferences the one-past-the-end pointer |
| p | `p - 2` | `int32_t *` | undefined | would be `a - 1`: outside the array, undefined at the subtraction even if never dereferenced |

The pair (l)/(m) is the one to remember: `*q + 1` and `q + 1` differ by whether the array has
decayed before the addition, and therefore by a factor of five in the distance moved.

## Exercise 2 — Predict the output

Output (from `ex02_predict.c`):

```text
R I A
9 6
FIRMW RMW 5
6
WMRIF
```

Trace. `s` holds `F I R M W A R E \0` at indices 0–8. `p` points at index 2.

1. `*p` is `s[2]` = `R`; `p[-1]` is `s[1]` = `I` (a negative index is fine while the result stays
   in the array); `*(p + 3)` is `s[5]` = `A`.
2. `sizeof s` is 9: eight characters and the terminator. `strlen(p)` counts from index 2 to the
   terminator: `RMWARE`, 6.
3. `p[3] = '\0'` writes to `s[5]`. Now `s` reads `FIRMW`, `p` reads `RMW`, `strlen(s)` is 5.
4. `&s[sizeof s - 1]` is `&s[8]`; `p` is `&s[2]`; the difference is 6 elements. Note that this
   does not depend on where the terminator is: it is pure pointer arithmetic.
5. `q` starts at `s + 5` (the new terminator) and walks down to `s`, printing `W M R I F`. The
   loop tests `q != s` *before* decrementing, so it never forms `s - 1`.

Follow-up: `s` still occupies 9 bytes; assigning a terminator changes the string's length, never
the array's size. Its bytes are now `F I R M W \0 R E \0`: the old tail is still there, which is
exactly how "leftover data after the terminator" leaks happen when a whole buffer is transmitted
instead of `strlen` bytes.

## Exercise 3 — Array, pointer, literal

1. **A.** `a` is an array holding its own copy of the characters.
2. **C.** `p` points at the literal; modifying a literal is undefined (C11 §6.4.5p7). On Linux it
   is a segmentation fault. It compiles because a literal's type is `char[5]`, not
   `const char[5]`.
3. **B.** `c` points to `const char`; assignment to a read-only location.
4. **B.** An array is not a modifiable lvalue; arrays cannot be assigned.
5. **A.** The pointer is re-aimed at another literal. No characters are copied.
6. **A.** Prints `5 8 4`: `a` is 4 characters plus terminator; `p` is a pointer; `b` was declared
   with 4 elements.
7. **C.** `b` has exactly 4 elements, so the initialiser's terminator was *not* stored (C allows
   this, C11 §6.7.9p14; C++ does not, and recent compilers warn). `b` is not a string; `strlen`
   reads past it.
8. **A.** `p` now points at the writable array `a`; the write changes `a[0]`.
9. **C.** Both operands decay to pointers and the comparison is of addresses. `a` is a distinct
   object from any literal, so the result is false in practice; the standard leaves it
   unspecified whether identical literals share storage, and gcc reports "comparison with string
   literal results in unspecified behavior".
10. **A.** Prints `x`. `c` is a pointer-to-const, which only restricts writes *through `c`*; the
    object is still writable through `a`, and `c` sees the change. `const` on a pointee is a
    property of the access path, not of the object.

## Exercise 4 — Declarations in both directions

All of these are compiled and used in `ex04_declarations.c`.

**Part A.**

- (a) `rx` is a pointer to const `uint8_t`.
- (b) `tx` is a const pointer to `uint8_t`.
- (c) `names` is an array of 8 pointers to `char`.
- (d) `line` is a pointer to an array of 80 `char`.
- (e) `cmp` is a pointer to a function taking two pointers to const `void` and returning `int`
  (the type `qsort` expects).
- (f) `handlers` is an array of 4 pointers to functions taking `int` and returning `void`.
- (g) `args` is a pointer to a const pointer to const `char`.
- (h) `f` is a function taking `int` and returning a pointer to an array of 3 pointers to `int`.
  Derivation: start at `f`; right: `(int)` — function taking int; left: `*` — returning pointer
  to; out of the parentheses, right: `[3]` — array of 3; left: `int *` — pointers to int.

**Part B.**

```c
const struct entry *table[16];                         /* (i) */
bool (*match)(const char *, size_t);                   /* (j) */
bool (*lookup(int which))(const char *, size_t);       /* (k) raw */
typedef bool (*match_fn)(const char *, size_t);
match_fn lookup(int which);                            /* (k) with typedef */
volatile uint32_t *const reg = …;                      /* (l) must be initialised */
```

For (l), read right to left: `reg` is a const pointer to a volatile `uint32_t`. A const object
that is never initialised is useless, so (l) always appears with an initialiser, typically an
address cast.

**Part C.**

- (a) `*rx = …` is rejected; `rx = …` is fine.
- (b) `tx = …` is rejected; `*tx = …` is fine.
- (g) `args = …` is fine; `*args = …` is rejected (the pointer it points to is const);
  `**args = …` is rejected (the characters are const).

## Exercise 5 — Five defects in twelve lines

**1–2. The defects.** Diagnostics quoted are from gcc 13.3 and clang 18.1 on this very function.

| # | Defect | Trigger | Consequence | Who reports it |
|---|---|---|---|---|
| 1 | `strncpy(tmp, name, sizeof tmp)` leaves `tmp` unterminated when `strlen(name) >= 16` | `name = "a-sixteen-char-name"` | `strlen(tmp)` and `strcat(out, tmp)` read past `tmp` | ASan: `stack-buffer-overflow`, `READ of size 17` in `strlen`, object `'tmp'` |
| 2 | `strcpy`/`strcat` into `out` have no bound | a `dir` of 60+ characters | writes past the caller's buffer | ASan: `stack-buffer-overflow`, `WRITE`, in `strcpy`, object `'out'` in the caller's frame |
| 3 | `sizeof(out)` is the size of a pointer (8), not 64 | always | the "bound" is meaningless | gcc and clang: `-Wsizeof-array-argument`; gcc also `-Wsizeof-pointer-memaccess` |
| 4 | `strncat`'s third argument is the maximum number of characters to *append*, not the size of the destination | even with a correct 64 | appends `.log` regardless of the space left | clang: "the value of the size argument to 'strncat' is wrong" (`-Wstrncat-size`) |
| 5 | `tolower(tmp[i])` with a plain `char` argument | a name containing a byte ≥ 0x80 (any UTF-8 non-ASCII character) on a platform where `char` is signed | undefined: negative argument to a `<ctype.h>` function | nothing at run time on glibc; `-Wconversion` only flags the `int`→`char` assignment. Found by review |
| 6 | `char out[64]` promises nothing: the parameter is `char *` | a caller passing a 16-byte buffer | overflow in the caller's buffer | nothing; the declaration merely looks checked |
| 7 | silent truncation of `name` to 16 characters, and no way to report failure (`void`) | any long name | a path for a *different* device name is returned as if correct | review; a test at the boundary |

Also worth a remark, though not memory errors: `strlen(tmp)` is re-evaluated on every iteration
(quadratic), and `int i` is compared with a `size_t` (`-Wsign-compare`).

Why the colleague's single test passed: `"Probe"` is short, ASCII, and `"/tmp"` is short. None of
the seven is exercised by a typical input, which is the general shape of string bugs: they live
at the limits.

**3. Rewrite.** See `ex05_log_path.c`. The decisions:

- The destination's size is a parameter. That removes 3 and 6 at the root.
- One `snprintf` call does the bounded formatting and tells us the needed length; there is no
  intermediate `tmp`, which removes 1 and 7, and no `strcpy`/`strcat`/`strncat`, which removes 2
  and 4.
- Truncation policy: **fail, do not truncate**. On failure the function returns `false` and
  leaves an empty string, never a truncated path — a truncated path names a different file.
- Lower-casing is done by an ASCII-only helper on the already-copied characters, which removes 5
  and leaves non-ASCII bytes untouched.

**4. Tests** (in the same file): exact fit (23 characters + terminator in a 24-byte buffer), one
character over, a name much longer than 16, non-ASCII bytes, size 0 and `NULL` arguments. Run
under ASan so that an off-by-one in the fit test would be a report rather than luck.

## Exercise 6 — `memmove` from nothing

See `ex06_memmove.c`. The rule: copy in the direction that reads each source byte before it can
be overwritten.

- Destination below source (`dst < src`): copy low to high. The write cursor trails the read
  cursor.
- Destination above source: copy high to low.
- Equal: nothing to do.

The backward loop is written `for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];`. This is the
idiom for counting down with an unsigned index: `i` takes the values `n … 1`, the index `i - 1`
takes `n-1 … 0`, and `i` never needs to be negative. The tempting
`for (size_t i = n - 1; i >= 0; i--)` never terminates, because an unsigned `i >= 0` is always
true (gcc reports it with `-Wtype-limits`, part of `-Wextra`), and for `n == 0` it starts at
`SIZE_MAX`.

The test compares against the library `memmove` for all 21 × 21 × 13 combinations of offsets and
lengths in a 32-byte buffer, which covers disjoint ranges, overlap in both directions, identical
pointers and `n == 0`.

**The written question.** The direction is chosen by comparing `dst` with `src`. The relational
operators on pointers are defined only when both point into the same array object (C11 §6.5.8p5);
`memmove` must also work for two unrelated objects, where `d < s` is undefined. The reference
solution therefore compares `(uintptr_t)d < (uintptr_t)s`. Converting a pointer to an integer is
implementation-defined rather than undefined, and on every flat-address-space platform (all of
ours) the integer order is the address order. A real C library is part of the implementation and
may simply compare the pointers; your portable code may not.

Is there a fully portable alternative? Yes, but it is not free: copy through a temporary buffer,
which is how the standard *describes* `memmove`'s semantics, at the cost of the extra storage.

## Exercise 7 — Hex encoder

See `ex07_hex_encode.c`. Points that are easy to get wrong:

- **The loop bound.** A pair needs two characters and there must still be room for the
  terminator afterwards: `w + 3 <= dst_size`. Written as `dst_size - w >= 3` it cannot overflow,
  because the loop maintains `w < dst_size`. Writing `w + 2 < dst_size` is equivalent; writing
  `w + 2 <= dst_size` is the off-by-one that loses the terminator.
- **`dst_size == 0`.** Nothing may be written, not even the terminator, so all writes are inside
  `if (dst_size > 0)`.
- **The return value** is `2 * n` whether or not it fitted — the `snprintf` convention — so the
  caller's truncation test is `ret >= dst_size`.
- **The digits table** is declared `char digits[16]` with sixteen separate character
  initialisers rather than `= "0123456789abcdef"`, which would be an array one element too small
  for the literal's terminator and draws a warning from recent compilers.
- `src[i] >> 4` and `src[i] & 0x0F` are in `0 … 15` because `uint8_t` is unsigned; with a plain
  `char` source the shift of a negative value would be a bug.

Whole-byte truncation matters to the reader of the log: `007f8` could be mistaken for two and a
half bytes of data; `007f` cannot.

## Exercise 8 — Layout of a 2-D array

`uint16_t` is 2 bytes; a row is 7 elements = 14 bytes (`0xE`); base `0x2000_0100`.

1. `sizeof m` = 5 · 7 · 2 = **70**; `sizeof m[0]` = 7 · 2 = **14**; `sizeof m[0][0]` = **2**.
2. Offset of `m[3][4]` = (3 · 7 + 4) · 2 = 25 · 2 = 50 = `0x32`. Address **`0x2000_0132`**.
3. `m + 2` points two rows on: 2 · 14 = **28**, type `ptrdiff_t`.
4. `*(m + 1)` is `m[1]`, type `uint16_t[7]`; as a value it decays to **`uint16_t *`** with value
   `0x2000_0100 + 14` = **`0x2000_010E`**.
5. By the layout formula `m[1][8]` would be at (1 · 7 + 8) · 2 = 30 and `m[2][1]` at
   (2 · 7 + 1) · 2 = 30: both **`0x2000_011E`**. They are *not* equivalent. `m[1][8]` means
   `*(m[1] + 8)`, and `m[1]` is an array of 7: `m[1] + 7` is its one-past-the-end pointer and
   `m[1] + 8` is outside it, so the arithmetic is undefined (C11 §6.5.6p8) although the address
   is inside `m`. In practice a compiler may assume `m[1][i]` never touches row 2 and optimise on
   that basis; UBSan reports `index 8 out of bounds for type 'uint16_t [7]'`.
6. `grid` has type `uint16_t **`, so `grid[0]` loads a *pointer*: the 4 bytes at `0x2000_0100`,
   which are really `m[0][0]` and `m[0][1]`. Those two `uint16_t` values are glued together and
   treated as an address `A`. `grid[0][0] = 0` then stores two zero bytes at `A`. If `m` is
   freshly zeroed, `A` is 0 and the write goes to address 0; otherwise it goes wherever the
   sample data happens to point. The cast silenced the compiler's
   `-Wincompatible-pointer-types` diagnostic; it did not make the types compatible.
   Correct: `void clear(uint16_t (*grid)[7], size_t rows);` called as `clear(m, 5);`. (A flat
   interface, `void clear(uint16_t *cells, size_t count)` with `clear(&m[0][0], 35)`, is widely
   used; strictly it walks past the end of row 0, the same objection as in part 5, so prefer the
   pointer-to-row form or make the storage a flat `uint16_t m[35]` and index it as `r * 7 + c`.)
7. Five pointers of 4 bytes = 20 bytes, plus the same 70 bytes of data: **90 bytes**, 20 of them
   in RAM even if the rows could be in flash. Each element access becomes two memory reads
   (fetch `rows[r]`, then the element) instead of one address computation and one read, and the
   rows need not be adjacent in memory.

## Exercise 9 — Who may alias whom?

The rule (C11 §6.7.3.1): if an object is accessed through a restrict-qualified pointer **and is
modified** during the pointer's lifetime, then every access to it must be through that pointer.
Objects that are only read may be reached through any number of pointers.

1. - (a) **Honours.** Three distinct objects.
   - (b) **Violates.** Every `x[i]` is modified through `out` and read through `in`. That each
     iteration reads before it writes is irrelevant; the promise is about objects, not about
     order.
   - (c) **Honours.** `out` covers `x[4..7]`, `in` covers `x[0..3]`: disjoint elements. The
     promise is per object accessed, not per array.
   - (d) **Violates.** `out` writes `x[1..7]`, `in` reads `x[0..6]`; `x[1..6]` are both modified
     through `out` and read through `in`.
   - (e) **Honours.** `x[0]` is reached through both `in` and `gain`, but nothing modifies it.
   - (f) **Violates.** `y[3]` is modified through `out` (when `i == 3`) and read through `gain`.
     Without `restrict` the result would change half-way through the loop; with it, the compiler
     may have loaded `*gain` once, and the behaviour is undefined.
2. Without `restrict` the compiler must assume a store to `out[i]` can change `*gain` and later
   `in[j]`. It must reload `*gain` on every iteration and keep the iterations in order. That
   blocks hoisting the load out of the loop and blocks straightforward vectorisation (computing
   several `out[i]` at once). Real compilers sometimes recover by emitting a run-time overlap test
   and two versions of the loop; `restrict` makes that unnecessary.
3. It breaks the strict aliasing rule (C11 §6.5p7): an object of type `float` is read through an
   lvalue of type `uint32_t`. Defined alternatives:
   - `uint32_t bits; memcpy(&bits, &f, sizeof bits);` — defined in C **and** C++; compilers
     reduce it to a register move.
   - a union, `union { float f; uint32_t u; } pun = { .f = f }; bits = pun.u;` — defined in C
     (reading a member other than the one last stored reinterprets the bytes), **not** in C++.

   In both cases also assert `sizeof(float) == sizeof(uint32_t)`.

## Exercise 10 — Parsing a time of day

See `ex10_parse_hms.c`. Structure: a helper parses one field and returns the position after it;
the caller checks the delimiter (`':'`, `':'`, `'\0'`) after each field, and writes the outputs
only after all three fields succeeded.

Why `strtoul` alone is not enough — the two traps the exercise asks for:

- `strtoul(" 12", …)` skips leading white space, so `" 12:34:56"` and `"12: 34:56"` would be
  accepted.
- `strtoul` accepts a sign. `strtoul("+1", …)` returns 1, so `"+1:02:03"` would be accepted.
  `strtoul("-1", …)` returns `ULONG_MAX` (the negation in unsigned arithmetic), which the range
  check happens to reject, but `"-0:00:00"` converts to 0 and would be accepted.

Both are closed by one test before the call: the field must *start with a digit*.

Other decisions:

- Base 10 is passed explicitly. With base 0, `"08"` would be read as octal `0` followed by the
  invalid digit `8`.
- "At most two digits" is checked with the end pointer: `stop - s > 2` rejects `"012"` and
  `"567"`.
- `errno == ERANGE` is still checked, for a field like `99999999999999999999999`; the range test
  would catch the clamped `ULONG_MAX` anyway, but relying on that is an accident.
- Outputs are written last, so failure leaves them untouched.

Rejected inputs in the test (23): empty; one field; two fields; trailing colon; missing first
field; empty middle field; hour 24; minute 60; second 60; trailing space; leading space; trailing
letter; space after a colon; plus sign; minus sign; minus in a later field; letter inside a
field; three-digit hour; minus zero; three-digit second; wrong delimiter; a fourth field; an
overflowing digit string.

## Exercise 11 — Design a bounded string builder

There is no single right answer. A strong design looks like this; compare the decisions, not the
names.

```c
typedef struct {
    char  *buf;        /* caller's storage                                   */
    size_t cap;        /* its size in bytes, including room for the NUL      */
    size_t len;        /* characters currently stored; always < cap if cap>0 */
    bool   truncated;  /* sticky: set by the first append that did not fit   */
} sbuf_t;

void        sbuf_init(sbuf_t *sb, char *buf, size_t cap);
void        sbuf_append(sbuf_t *sb, const char *s);
void        sbuf_append_n(sbuf_t *sb, const char *s, size_t n);
void        sbuf_printf(sbuf_t *sb, const char *fmt, ...);
bool        sbuf_ok(const sbuf_t *sb);         /* false once truncated */
size_t      sbuf_len(const sbuf_t *sb);
const char *sbuf_cstr(const sbuf_t *sb);       /* never NULL */
```

1. **State and invariants.** `buf`, `cap`, `len`, `truncated`. Invariants, true after every call:
   `len < cap` (when `cap > 0`), and `buf[len] == '\0'`. The length is stored so that appending is
   O(length of the fragment), not O(length of the message), and so that no function ever calls
   `strlen` on the buffer.
2. **Overflow policy.** A sticky error flag: the first append that does not fit sets `truncated`
   and every later append is a no-op. The top-level caller checks `sbuf_ok()` once, at the end.
   This is the important idea: per-call return values would be ignored in practice, and the code
   that knows what to do about a truncated message is the caller at the top, not the helper that
   appended a field. Whether the overflowing fragment is partially appended is a real choice.
   Partial append shows as much as possible (good for a human reading a log); all-or-nothing
   keeps fields intact (necessary if the output is parsed by a machine). Document which.
3. **Formatted append.** `vsnprintf(sb->buf + sb->len, sb->cap - sb->len, fmt, ap)` writes
   directly into the remaining space and returns the length needed; compare it with the space
   left to detect truncation. No second buffer.
4. **Always a valid string.** Yes, by the second invariant, including after overflow and for
   `cap == 1`. A fault handler or a debugger that prints `buf` at an arbitrary moment must not run
   off the end; that is exactly the moment when nobody can check a flag first.
5. **Degenerate arguments.** `NULL` builder: every function returns immediately (and `sbuf_cstr`
   returns `""`). `cap == 0`: `init` marks the builder truncated and nothing is ever written.
   Deciding this in the header means no caller has to guess.
6. **`const`.** The query functions take `const sbuf_t *`; every source string and format is
   `const char *`.

Comparison points: `snprintf` returns the *needed* length, which lets a caller allocate and
retry — your builder cannot report how much space the whole message wanted unless you also
accumulate a "wanted" counter. The kernel's `seq_buf` has the same sticky-overflow idea and an
explicit `seq_buf_has_overflowed()`. C++ `std::string` simply grows, which is the option a
heap-less system does not have.

## Exercise 12 — Read the report

1. The faulting address is `0x…9034`; `samples` starts at `0x…9020`. The difference is `0x14` =
   20 bytes = 10 elements of 2 bytes. So **`i == 10`**, the first index past the array — which
   the report also says directly: "0 bytes after global variable 'samples' … of size 20".
2. `main` passes `sizeof samples` (20, the size in **bytes**) where `average` expects the number
   of **elements** (10). The defect is on line 19, in the caller. The report names line 12, the
   place where the invalid read happened; the first frame is the symptom, and the argument that
   made it invalid came from frame `#1`.
3. The loop runs `i = 0 … 19`: **10 elements** (20 bytes) beyond the array.
4. 253 = 5072 / 20 (integer division of 253.6): the ten real samples sum to 5072, and if the ten
   out-of-bounds elements all happened to be zero the sum stays 5072 while the divisor is 20.
   Plausible, because the bytes after a small global are often zero padding or zero-initialised
   data. It cannot be relied on: what follows `samples` depends on the compiler, the link order
   and the other globals; the read is undefined behaviour. The dangerous part is precisely that
   the program printed a plausible number and exited with status 0.
5. Both arguments have the right *types* (`const uint16_t *`, `size_t`). The language has no way
   to express "a count of elements of that array", so there is nothing to diagnose. This is the
   cost of passing the length separately, and the reason to use one macro (`ARRAY_LEN`)
   consistently.
6. `average(samples, ARRAY_LEN(samples))` — see `ex12_average.c`, which prints 507. The second
   defect: `average(…, 0)` divides by zero. (A third, smaller one: the result is narrowed to
   `unsigned` without comment; harmless for 16-bit samples, since the mean of `uint16_t` values
   always fits.)
