---
id: tb-1-02-pointers-arrays-strings-exercises
title: "Exercises — Pointers, arrays and strings"
type: doc
domain: c
tags: [pointers, arrays, strings, exercises]
updated: 2026-12-22
---

# 1.02 — Pointers, arrays and strings: exercises

Twelve exercises for [chapter 1.02](README.md). Difficulty: ★ recall and direct application ·
★★ needs a careful trace or a short program · ★★★ needs design decisions or several ideas at
once · ★★★★ open-ended.

Rules that apply to every exercise:

- Work on paper first where the exercise says "by hand", then check with the compiler.
- Code must compile with `-std=c11 -Wall -Wextra -Wpedantic -Werror` under gcc and clang and run
  clean under `-fsanitize=address,undefined`.
- Assume a little-endian machine with 8-bit bytes. Where pointer size matters the exercise says
  which platform to assume.
- Solutions are in a separate directory (`solutions/`). Open it only after you have an answer you
  would defend.

---

## Exercise 1 — What is that expression? (★, concept)

Assume a Cortex-M4: pointers are 4 bytes, `int32_t` is 4 bytes. The linker has placed `a` at
address `0x2000_0000`.

```c
int32_t   a[5] = {10, 20, 30, 40, 50};
int32_t  *p    = a + 1;
int32_t (*q)[5] = &a;
```

For each expression give its **type** and its **value** (addresses in hex). If an expression is
not valid C, or evaluating it is undefined, say so and say why.

| # | Expression |
|---|---|
| a | `a` (used as a value) |
| b | `&a` |
| c | `*a` |
| d | `a + 3` |
| e | `&a + 1` |
| f | `sizeof a` |
| g | `sizeof p` |
| h | `sizeof *q` |
| i | `p[2]` |
| j | `*(p - 1)` |
| k | `(*q)[4]` |
| l | `*q + 1` |
| m | `q + 1` |
| n | `&a[5] - p` |
| o | `a[5]` |
| p | `p - 2` |

## Exercise 2 — Predict the output (★★, predict-the-output)

Write down exactly what this program prints, line by line, before running it. Assume a 64-bit
host.

```c
#include <stdio.h>
#include <string.h>

int main(void)
{
    char  s[] = "FIRMWARE";
    char *p   = s + 2;

    printf("%c %c %c\n", *p, p[-1], *(p + 3));
    printf("%zu %zu\n", sizeof s, strlen(p));

    p[3] = '\0';
    printf("%s %s %zu\n", s, p, strlen(s));
    printf("%td\n", &s[sizeof s - 1] - p);

    char *q = s + strlen(s);
    while (q != s) {
        --q;
        putchar(*q);
    }
    putchar('\n');
    return 0;
}
```

Then answer: after the assignment `p[3] = '\0'`, how many bytes does `s` occupy, and what do the
bytes after the new terminator contain?

## Exercise 3 — Array, pointer, literal (★★, analysis)

```c
char        a[]  = "boot";
char       *p    = "boot";
const char *c    = "boot";
char        b[4] = "boot";
```

For each numbered statement below, taken independently and placed after those four declarations,
classify it as **(A)** well-defined, **(B)** a compile-time error, or **(C)** compiles but has
undefined or unspecified behaviour. Justify each answer in one sentence. For statement 6 also
give the three numbers on a 64-bit host.

1. `a[0] = 'r';`
2. `p[0] = 'r';`
3. `c[0] = 'r';`
4. `a = "root";`
5. `p = "root";`
6. `printf("%zu %zu %zu\n", sizeof a, sizeof p, sizeof b);`
7. `printf("%zu\n", strlen(b));`
8. `p = a; p[0] = 'f';`
9. `if (a == "boot") puts("same");`
10. `c = a; a[1] = 'x'; putchar(c[1]);`

## Exercise 4 — Declarations in both directions (★★, concept)

**Part A.** Translate each declaration into one English sentence of the form "x is a …".

```c
(a) const uint8_t *rx;
(b) uint8_t *const tx;
(c) char *names[8];
(d) char (*line)[80];
(e) int (*cmp)(const void *, const void *);
(f) void (*handlers[4])(int);
(g) const char *const *args;
(h) int *(*f(int))[3];
```

**Part B.** Write the C declaration for each description.

- (i) `table` is an array of 16 pointers to `const struct entry`.
- (j) `match` is a pointer to a function taking a `const char *` and a `size_t` and returning
  `bool`.
- (k) `lookup` is a function taking an `int` and returning a pointer to a function of the type
  described in (j). Write it twice: once without `typedef`, once with a `typedef` named
  `match_fn`.
- (l) `reg` is a const pointer to a `volatile uint32_t` (the pointer never changes; what it
  points at may change behind the program's back).

**Part C.** For (a), (b) and (g): which of `x = …`, `*x = …` and (where applicable) `**x = …`
does the compiler reject?

## Exercise 5 — Five defects in twelve lines (★★★, debugging)

A colleague wrote this function to build a log-file path such as `/var/log/sensor7.log` from a
directory and a device name. It passed their one test (`dir = "/tmp"`, `name = "Probe"`).

```c
#include <ctype.h>
#include <string.h>

/* Build "<dir>/<name in lower case>.log" in out. */
void make_log_path(char out[64], const char *dir, const char *name)
{
    char tmp[16];

    strncpy(tmp, name, sizeof(tmp));
    for (int i = 0; i < strlen(tmp); i++)
        tmp[i] = tolower(tmp[i]);
    strcpy(out, dir);
    strcat(out, "/");
    strcat(out, tmp);
    strncat(out, ".log", sizeof(out));
}
```

1. Find every defect. There are at least five distinct ones; a defect is distinct if fixing the
   others would not fix it.
2. For each: give a concrete input (or caller) that triggers it, the consequence, and which tool
   would have reported it — name the compiler warning, or the class of sanitizer report.
3. Rewrite the function. Change the signature so that the defects of this kind cannot be
   reintroduced by a caller, and make failure visible to the caller. State your truncation
   policy in the function's comment.
4. Write tests that would have caught each original defect.

## Exercise 6 — `memmove` from nothing (★★, implementation)

Implement

```c
void *my_memmove(void *dst, const void *src, size_t n);
```

with the semantics of the standard `memmove`, without calling `memmove`, `memcpy` or any other
library function. It must be correct when the ranges overlap in either direction, when they are
identical, and when `n` is 0.

Write a test program that compares your function against the library's `memmove` for every
combination of destination offset, source offset and length inside a small buffer.

Finally, answer in writing: your implementation must decide which way to copy. Which comparison
did you use to decide, and is that comparison defined by the C standard when `dst` and `src`
point into different objects?

## Exercise 7 — Hex encoder with an `snprintf`-style contract (★★, implementation)

Firmware logs often print binary data as hexadecimal text. Implement

```c
size_t hex_encode(char *dst, size_t dst_size, const uint8_t *src, size_t n);
```

Requirements:

- Each input byte becomes two lowercase hex characters, most significant nibble first.
- The output is NUL-terminated whenever `dst_size > 0`.
- Never write more than `dst_size` bytes. If the output does not fit, write as many *whole* bytes
  (pairs of characters) as fit; never half a byte.
- Return the number of characters the complete output needs (excluding the terminator),
  regardless of `dst_size`, so that the caller can detect truncation exactly as with `snprintf`.
- `dst_size == 0` is allowed, and then `dst` may be `NULL`.
- Do not use `snprintf` or `sprintf`.

Write tests covering exact fit, one byte short, sizes 0 to 3, and `n == 0`.

## Exercise 8 — Layout of a 2-D array (★★★, analysis)

On a Cortex-M4 (4-byte pointers) the linker has placed this object at `0x2000_0100`:

```c
uint16_t m[5][7];
```

Answer by hand, showing the arithmetic.

1. `sizeof m`, `sizeof m[0]`, `sizeof m[0][0]`.
2. The address of `m[3][4]`.
3. The value and type of `(char *)(m + 2) - (char *)m`.
4. The type and value of `*(m + 1)` when used as a value.
5. `&m[1][8]` and `&m[2][1]`: compute both addresses. Is reading `m[1][8]` equivalent to reading
   `m[2][1]`? Explain precisely.
6. A function is declared `void clear(uint16_t **grid, size_t rows, size_t cols);` and called as
   `clear((uint16_t **)m, 5, 7);`. Describe step by step what the first `grid[0][0] = 0;` inside
   it does with the memory at `0x2000_0100`. Then write a correct declaration and call.
7. The table is to be changed into an array of five pointers to separately stored rows. How many
   bytes does the new representation need in total, and what is the extra run-time cost of
   reading one element?

## Exercise 9 — Who may alias whom? (★★★, analysis)

```c
void scale(float *restrict out, const float *restrict in,
           const float *restrict gain, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        out[i] = in[i] * *gain;
    }
}

float x[8], y[8], g;
```

1. For each call, say whether it honours the `restrict` promises, and why.
   - (a) `scale(y, x, &g, 8);`
   - (b) `scale(x, x, &g, 8);`
   - (c) `scale(x + 4, x, &g, 4);`
   - (d) `scale(x + 1, x, &g, 7);`
   - (e) `scale(y, x, &x[0], 8);`
   - (f) `scale(y, x, &y[3], 8);`
2. Suppose all three `restrict` qualifiers are removed. What must the compiler now do on every
   iteration that it could avoid before, and which optimisation of the loop does that prevent?
3. A different function contains
   `uint32_t bits = *(uint32_t *)&f;` where `f` is a `float`. Which rule does this break? Give
   two ways to obtain the same bits with defined behaviour, and say which one also works in C++.

## Exercise 10 — Parsing a time of day (★★★, implementation)

Implement

```c
bool parse_hms(const char *s, unsigned *h, unsigned *m, unsigned *sec);
```

for text of the form `H:M:S`.

- Each field is one or two decimal digits. Ranges: hours 0–23, minutes 0–59, seconds 0–59.
- Nothing else may appear: no white space anywhere, no sign, no extra fields, no trailing
  characters.
- `"08:09:09"` is valid (a leading zero must not be taken as octal).
- On success return `true` and store all three values. On failure return `false` and leave all
  three outputs unmodified.
- Use the `strtol` family for the digit conversion and use its end pointer to move through the
  string. Do not use `sscanf`.

Before coding, write down at least fifteen inputs that must be rejected, each for a different
reason. Your tests must include them. Two of the inputs must be ones that a naive
`strtoul`-and-check-the-delimiter implementation accepts.

## Exercise 11 — Design a bounded string builder (★★★★, design)

A logging module on a microcontroller with no heap needs to assemble messages such as
`"[00:12:07] temp=21.5C rh=40% id=3f9a"` piece by piece in a caller-supplied buffer, from
several functions that each append a fragment.

Design the interface of a small "string builder" for this. Deliver a header file (types and
function prototypes with documentation comments) and one page of rationale. Do **not** implement
it. Your design must answer:

1. What state does the builder hold, and what invariants relate its fields at all times?
2. What happens when a fragment does not fit: partial append, no append, or something else? How
   does the *final* caller, several function calls later, find out that the message is
   incomplete, without checking a return value after every append?
3. How are formatted fragments (`printf`-style) appended without a second buffer?
4. Is the buffer contents always a valid NUL-terminated string, even between calls and even after
   an overflow? Why does that matter if a fault handler dumps the buffer?
5. What does every function do when handed a `NULL` builder or a zero-capacity buffer?
6. Which functions take `const` pointers?

Then compare your design with two existing ones you can read: `snprintf`'s contract, and the
Linux kernel's `seq_buf` (or any string-builder type from a language you know). Note one thing
each does that yours does not.

## Exercise 12 — Read the report (★★, debugging)

The program below is supposed to print the average of ten ADC samples.

```c
/* average.c */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static uint16_t samples[10] = {512, 498, 505, 520, 515, 501, 499, 508, 511, 503};

static unsigned average(const uint16_t *s, size_t n)
{
    unsigned long sum = 0;

    for (size_t i = 0; i < n; i++) {
        sum += s[i];
    }
    return (unsigned)(sum / n);
}

int main(void)
{
    printf("average = %u\n", average(samples, sizeof samples));
    return 0;
}
```

Built normally it prints `average = 253` and exits with status 0. Built with
`gcc -std=c11 -Wall -Wextra -O0 -g -fsanitize=address` (no warnings) it prints this instead
(start-up frames removed, file paths shortened to the file name):

```text
==15921==ERROR: AddressSanitizer: global-buffer-overflow on address 0x55f91d709034 at pc 0x55f91d706256 bp 0x7ffe0b433350 sp 0x7ffe0b433340
READ of size 2 at 0x55f91d709034 thread T0
    #0 0x55f91d706255 in average average.c:12
    #1 0x55f91d706299 in main average.c:19

0x55f91d709034 is located 0 bytes after global variable 'samples' defined in 'average.c:5:17' (0x55f91d709020) of size 20
SUMMARY: AddressSanitizer: global-buffer-overflow average.c:12 in average
```

Using only the source and the report:

1. Which value of `i` caused the report? Derive it from the two addresses in the report.
2. What is the defect, in one sentence? On which line is it — the line the report names, or
   another one?
3. Without the sanitizer, how many elements beyond the array would the loop have read?
4. The unsanitized run printed 253. The correct average is 507. Propose an explanation for 253
   that is consistent with the numbers, and say why you cannot rely on that explanation.
5. Why did the compiler not warn?
6. Fix the program. Then name a second, unrelated defect in `average` that the fix does not
   remove.
