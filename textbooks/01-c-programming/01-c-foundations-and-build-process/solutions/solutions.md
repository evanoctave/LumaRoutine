---
id: tb-1-01-c-foundations-and-build-process-solutions
title: "Solutions — C foundations and the build process"
type: doc
domain: c
tags: [c, build-process, types, linker, make, printf, solutions]
updated: 2026-12-22
---

# 1.01 — C foundations and the build process: worked solutions

Solutions to the exercises of chapter 1.01. Read a solution only after committing to your own
answer in writing: the value of these exercises is in the prediction, not in the reading.

Every program and every piece of tool output below was produced by the sources in this
directory, on Linux x86-64 with GCC 13.3 (and Clang 18.1 where stated). Reproduce it with:

```console
$ make run     # build everything, print the outputs quoted here
$ make test    # build, run and check; also tests sensor_project/ and the lab reference
$ make arm-check   # needs arm-none-eabi-gcc: proves the ILP32 column of exercise 3
```

Addresses, section sizes and the wording of diagnostics differ between compilers and versions.
The reasoning does not.

| Exercise | Source |
|---|---|
| 2 | `ex02_predict.c` |
| 3 | `ex03_types.c` |
| 4 | `ex04/main.c`, `ex04/uart.c`, `ex04/log.c` |
| 5 | `ex05_fixedpoint.c` |
| 6 | `ex06_fixed.c` |
| 7 | `ex07_print_base.c` |
| 8 | `ex08/` (the Makefile as printed, plus `decisions.sh`) |
| 9, 10 | `sensor_project/` |
| 11 | `ex11_port.c` |
| 12 | `ex12_sections.c` |
| Lab | `lab/` |

---

## Exercise 1 — Who is speaking?

The form of a message identifies its author: `file:line:column:` comes from the preprocessor
or compiler, `ld:` plus an object file name comes from the linker, `make:` from make, and
`runtime error:` from code that is already running.

| | Produced by | First thing to check |
|---|---|---|
| (a) | preprocessor | Is the header's directory on the include path (`-I`)? Is the name spelled exactly, including case? |
| (b) | compiler proper (parser) | The end of the statement *before* line 12: the parser only notices the missing `;` when the next token arrives. |
| (c) | linker | Which object file should define `adc_counts_to_mv`, and is it on the link line? Then: same spelling? Accidentally `static`? |
| (d) | compiler proper (format checking, `-Wformat`) | The type of argument 2; use the `<inttypes.h>` macro, here `PRIu64`. |
| (e) | linker | Where `tx_count` is defined: two source files, or a header that defines it instead of declaring it. |
| (f) | make | The path in the Makefile's prerequisite list (or in a stale generated dependency file): the header was moved, renamed or deleted. No compiler has run yet. |
| (g) | preprocessor (`#error` directive) | Why `F_CPU` is undefined: a missing `-DF_CPU=...` or a configuration header that was not included. |
| (h) | the running program (UndefinedBehaviorSanitizer instrumentation) | The values reaching line 21; the build itself succeeded. |

**Still possible when every `.c` file compiles silently:** (c), (e), (f) and (h).

- (c) and (e): the compiler sees one translation unit at a time; only the linker sees the
  whole program, so only it can notice a name with no definition or with two.
- (f): make decides *whether* to run the compiler, from file names and timestamps; it fails
  before any compilation if a prerequisite cannot be found or made.
- (h): undefined behaviour that depends on run-time values is invisible at compile time.

(a), (b), (d) and (g) are compile-stage diagnostics, so they contradict the premise.

---

## Exercise 2 — Predict the output

```text
0 8 0 1 2 6
3 -3 -1
```

| | As written | As evaluated | Value | Why |
|---|---|---|---|---|
| `r1` | `flags & 0x04u == 0x04u` | `flags & (0x04u == 0x04u)` | 0 | `==` binds tighter than `&`. The comparison is 1, and `0x06 & 1` is 0. |
| `r2` | `1u << 2 + 1` | `1u << (2 + 1)` | 8 | `+` binds tighter than `<<`. |
| `r3` | `b != 0 && probe(a / b)` | `(b != 0) && probe(a / b)` | 0 | `b != 0` is false, so the right operand is never evaluated: no division by zero and no call. |
| `r4` | <code>probe(0) &#124;&#124; probe(7) &#124;&#124; probe(9)</code> | <code>(probe(0) &#124;&#124; probe(7)) &#124;&#124; probe(9)</code> | 1 | `probe(0)` is 0, so `probe(7)` runs and is non-zero; the result is already known, so `probe(9)` never runs. The result of a logical operator is 0 or 1, never 7. |
| `r5` | `hits` | | 2 | `probe` was called exactly twice, both times in `r4`. |
| `r6` | `(a++, a + b)` | | 6 | The comma operator sequences its operands: `a` becomes 6 first, then `6 + 0`. |

Second line: integer division truncates toward zero, so `7 / 2` is 3 and `-7 / 2` is −3 (not
−4). The remainder satisfies `(a / b) * b + a % b == a`: `(-3) * 2 + r == -7` gives `r == -1`,
so the remainder takes the sign of the dividend.

**The rejected lines.** The `r1` and `r2` lines, both through `-Wparentheses`, which is part of
`-Wall`:

```text
ex02_predict.c:23:25: error: suggest parentheses around comparison in operand of '&' [-Werror=parentheses]
ex02_predict.c:24:22: error: suggest parentheses around '+' inside '<<' [-Werror=parentheses]
```

Clang words them more directly ("`&` has lower precedence than `==`; `==` will be evaluated
first") and files the second under `-Wshift-op-parentheses`. The author meant
`(flags & 0x04u) == 0x04u`, which is 1 because bit 2 of `0x06` is set, and `(1u << 2) + 1`,
which is 5. This directory's Makefile compiles this one file with `-Wno-parentheses` so that
its real output can be shown; real code should never need that flag.

---

## Exercise 3 — Types and literals on two machines

Host output (`ex03_types.c`):

```text
(a) sizeof(long)              = 8
(b) sizeof('A')               = 4
(c) 2147483648 has type       long
(d) (uint8_t)(250 + 10)       = 4
(e) (uint8_t)250 + (uint8_t)10 = 260
(f) -1 < 1u                   = 0
(g) sizeof(3.0f * 2) = 4, sizeof(3.0f * 2.0) = 8
(h) char c = 200; c == 200 is 0 (plain char is signed here)
```

The ILP32 column is proved, without running anything, by the `_Static_assert` lines that
`make arm-check` compiles with `arm-none-eabi-gcc -DEXPECT_ILP32`.

| | Host (LP64) | Target (ILP32) | Reasoning |
|---|---|---|---|
| (a) | 8 | 4 | `long` is the type that differs between the two data models. The standard only promises at least 32 bits. |
| (b) | 4 | 4 | In C a character constant has type `int`, so this is `sizeof(int)`. (In C++ it is `char` and the answer is 1.) |
| (c) | `long` | `long long` | An unsuffixed decimal constant takes the first of `int`, `long`, `long long` that can hold it. $2^{31}$ does not fit a 32-bit `int`; it fits a 64-bit `long` on the host, and only `long long` on the target. |
| (d) | 4 | 4 | `250 + 10` is the `int` 260. Conversion to an unsigned type is defined as reduction modulo $2^8$: $260 - 256 = 4$. |
| (e) | 260, `int` | 260, `int` | Both operands are promoted to `int` before the addition, so nothing wraps. The cast in (d) happens *after* the addition; here the casts happen *before* it. |
| (f) | 0 | 0 | `int` and `unsigned int` have the same rank, so the `int` operand is converted to `unsigned`: −1 becomes `UINT_MAX` = 4 294 967 295, which is not less than 1. |
| (g) | `float`; `double` | same | Usual arithmetic conversions: an `int` meeting a `float` becomes `float`; a `float` meeting a `double` becomes `double`. On a Cortex-M4F the second product is computed in software. |
| (h) | 0 | 1 | Host: `char` is signed with range −128 … 127; 200 does not fit, the conversion is implementation-defined, and GCC and Clang produce 200 − 256 = −56. `c == 200` promotes `c` to the `int` −56. Target: the Arm EABI makes plain `char` unsigned, so `c` is 200. |

(a) and (c) differ because the sizes of the basic types differ; (h) differs because the
signedness of `char` differs. (b), (d), (e), (f) and (g) must agree on any platform with 8-bit
bytes and a 32-bit `int`, because they depend only on promotion and conversion rules.

**Warnings.** For (f), `-Wsign-compare`, which `-Wextra` enables for C:
`comparison of integer expressions of different signedness: 'int' and 'unsigned int'`.
For (h) on the host GCC gives two: `-Woverflow` on the initialisation ("overflow in conversion
from 'int' to 'char' changes value from '200' to '-56'", enabled by default) and
`-Wtype-limits` on the comparison ("comparison is always false due to limited range of data
type", in `-Wextra`). Clang calls them `-Wconstant-conversion` and
`-Wtautological-constant-out-of-range-compare`. `arm-none-eabi-gcc` gives neither, because
there the code is correct: the same line is a bug on one platform and fine on the other, which
is the argument for `uint8_t` when you mean a byte.

`ex03_types.c` writes (f) as `(unsigned)-1 < 1u` and performs the comparison of (h) in a helper
function, because the expressions as printed in the exercise are rejected by `-Werror`.

---

## Exercise 4 — Read three symbol tables

1. **Visible to other object files** (upper-case, defined): `main`, `init_uart`, `log_write`,
   and `tx_count` from both `uart.o` and `log.o`. **Not visible** (lower-case): `rx_buf` and
   both `send_byte`s. The `U` lines are not definitions at all: they are requests.

2. **No problem.** `t` means a function with internal linkage, which is what `static` produces.
   Each is private to its translation unit; the linker never matches a local symbol against
   anything in another file, so the two cannot clash and cannot be confused.

3. **`rx_buf`:** `b` says internal linkage (`static`), static storage duration, and a zero
   initial value (no initializer, or an explicit zero), living in `.bss`. Not knowable from
   this listing: its type and its size. `nm -S` would add the size; the type is not recorded in
   the symbol table at all, which is exactly why the linker cannot check types.

4. Any definition with external linkage and a non-zero initializer, for example
   `uint32_t tx_count = 1;`. With a zero initial value the object would be placed in `.bss`
   and the line would read `B tx_count`.

5. Two errors; `make run` shows the real ones:

   ```text
   /usr/bin/ld: build/ex04/log.o:(.data+0x0): multiple definition of `tx_count'; build/ex04/uart.o:(.data+0x0): first defined here
   /usr/bin/ld: build/ex04/uart.o: in function `send_byte':
   uart.c:(.text+0x18): undefined reference to `ring_put'
   ```

   - *Multiple definition of `tx_count`:* `uart.o` and `log.o` both show `D tx_count`. Open
     `uart.c` and `log.c`: either both define it, or both include a header that defines it.
   - *Undefined reference to `ring_put`:* `uart.o` needs it and no object defines it. Open
     `uart.c` to see what it expects, then look for the file that was supposed to provide it:
     never written, not on the link line, spelled differently, or declared `static` there.

   `main.o`'s three undefined symbols are all satisfied (`init_uart`, `log_write`, and
   `tx_count`, the last one twice over), so there is no error about `main.o`.

6. Keep exactly one definition of `tx_count`, in the module that owns it (say `uart.c`);
   delete the other; put `extern uint32_t tx_count;` in `uart.h` and include that header in
   `uart.c`, `log.c` and `main.c`. Provide `ring_put`: add the source file that defines it to
   the link. The header is also where the prototypes of `init_uart` and `log_write` belong:
   `main.c` currently declares them by hand, which compiles but lets the declarations drift
   away from the definitions without any tool noticing.

---

## Exercise 5 — Rounding division and a unit conversion

Source: `ex05_fixedpoint.c`. Output: `-273.15 C = -459.67 F`, `ex05: all checks passed`.

1. **Why the unsigned trick fails.** C division truncates toward zero, so for a negative
   numerator adding half the divisor moves the value the wrong way. Take $-8 / 3 = -2.67$,
   which should round to −3: $(-8 + 1) / 3 = -7 / 3$ truncates to −2. The half case fails too:
   $-5 / 2 = -2.5$ should become −3 (halves away from zero), but $(-5 + 1) / 2 = -2$.

2. **The function.** Add the half for non-negative numerators and subtract it for negative
   ones, so that truncation toward zero always lands on the nearest integer:

   ```c
   static int32_t div_round_nearest(int32_t num, int32_t den)
   {
       int32_t half = den / 2;
       return (num >= 0) ? (num + half) / den : (num - half) / den;
   }
   ```

   The adjustment must not overflow: the function is valid for
   $|num| \le \text{INT32\_MAX} - den / 2$. Signed overflow is undefined behaviour, so this is
   a real precondition and belongs in the function's comment.

3. **The conversion.** In hundredths: $F_{centi} = C_{centi} \cdot 9 / 5 + 3200$. Multiply
   first, divide last, so that precision is lost only once:

   ```c
   static int32_t centi_c_to_centi_f(int32_t centi_c)
   {
       return div_round_nearest(centi_c * 9, 5) + 3200;
   }
   ```

   Range: `centi_c * 9` plus the half of 2 must fit in `int32_t`, so
   $|C_{centi}| \le (2\,147\,483\,647 - 2) / 9 = 238\,609\,293$, more than two million
   degrees. The source documents the rounder bound of 100 000 000.

   Worked check: $-27315 \times 9 = -245\,835$; $(-245\,835 - 2) / 5 = -49\,167.4$, truncated
   to −49 167; plus 3200 gives −45 967, which is −459.67 °F.

4. **The checks** are in `main`; note the pairs that only a correct negative branch passes:
   `-5/2 → -3`, `-7/2 → -4`, `-2/3 → -1`, and `-0.01 °C → 31.98 °F` (−1.8 rounds to −2).

5. **Printing.** For a value `f` in hundredths, `printf("%d.%02d", f / 100, f % 100)` is wrong
   for negative values in two ways. For −50 (−0.50), `f / 100` is 0, which prints without a
   sign, and `f % 100` is −50, giving `0.-50`. The fix is to print the sign, the whole part
   and the fraction separately from the absolute value:

   ```c
   printf("%s%" PRId32 ".%02" PRId32, f < 0 ? "-" : "", (f < 0 ? -f : f) / 100, (f < 0 ? -f : f) % 100);
   ```

   (`-f` overflows for `INT32_MIN`; the documented input range excludes it.)

---

## Exercise 6 — The statistics program

Corrected source: `ex06_fixed.c`.

**1. The defects.**

| # | Line | Defect | What the standard says / what you see |
|---|---|---|---|
| 1 | `scanf("%s", name)` | No field width. | Any name of 8 or more characters writes past `name`: undefined behaviour. Typically a corrupted neighbouring variable or `*** stack smashing detected ***`. |
| 2 | `scanf("%d", sample_count)` | Passes the *value* of an uninitialised variable where a pointer is required. | `scanf` stores through a garbage address: undefined, usually a segmentation fault. |
| 3 | same line | Even with `&`, `%d` requires `int *`, not `uint32_t *`. | Wrong signedness; `-5` would be accepted and become 4 294 967 291 samples. |
| 4 | `scanf("%d", &v)` | `%d` stores a 4-byte `int` into a 2-byte `int16_t`. | Two bytes next to `v` are overwritten: undefined. May appear to work, then break when the stack layout changes. |
| 5 | all three `scanf` calls | Return values ignored. | On non-numeric input nothing is stored, `v` stays indeterminate, the bad characters stay in the stream, and the loop adds garbage `sample_count` times. |
| 6 | `%d` for `sample_count` | `uint32_t` is not `int`. | Wrong for values above `INT_MAX` on the host; a type mismatch on the target, where `uint32_t` is `unsigned long`. |
| 7 | `%d` for `total` | `int64_t` is not `int`. | Undefined; on the host the low 32 bits are printed, on a 32-bit target the following arguments are misread as well. |
| 8 | `%f` for `total / sample_count` | The argument is an integer. | Undefined; `printf` reads a floating-point register that was never loaded, so the "mean" is whatever was left there. |
| 9 | `total / sample_count` | Integer division: the fraction is discarded before anything is printed. | A mean of 51.75 could only ever print as 51. |
| 10 | same expression | `sample_count` may be 0. | Division by zero: undefined; on x86 the process is killed by `SIGFPE`. |

**2. What the compilers reported.** GCC 13.3, five diagnostics:

```text
ex06_buggy.c:13:13: error: format '%d' expects argument of type 'int *', but argument 2 has type 'uint32_t' {aka 'unsigned int'} [-Werror=format=]
ex06_buggy.c:16:17: error: format '%d' expects argument of type 'int *', but argument 2 has type 'int16_t *' {aka 'short int *'} [-Werror=format=]
ex06_buggy.c:19:38: error: format '%d' expects argument of type 'int', but argument 4 has type 'int64_t' {aka 'long int'} [-Werror=format=]
ex06_buggy.c:19:47: error: format '%f' expects argument of type 'double', but argument 5 has type 'int64_t' {aka 'long int'} [-Werror=format=]
ex06_buggy.c:13:5: error: 'sample_count' is used uninitialized [-Werror=uninitialized]
```

Clang 18.1 reported the same five in its own words. That covers defects 2, 4, 7 and 8.
**Neither compiler reported** the unbounded `%s` (1), the ignored return values (5), the
signedness mismatch of `%d` with `uint32_t` (6; GCC has `-Wformat-signedness` for it, outside
`-Wall -Wextra`), the integer division (9) or the possible division by zero (10). Defect 3 is
hidden behind defect 2. The lesson: the format checker compares types, and is very good at it;
it knows nothing about buffer sizes, about what input will arrive, or about what you meant to
compute. A clean build is necessary, not sufficient.

**3. The corrections**, all visible in `ex06_fixed.c`: `%7s` (array size minus one, leaving
room for the terminator); `"%" SCNu32` with `&sample_count`; `"%" SCNd16` for the `int16_t`;
every `scanf` result compared with 1; `PRIu32` and `PRId64` for printing; an explicit branch
for zero samples; and `(double)total / (double)sample_count` so that the division is done in
floating point and `%.2f` receives a `double`.

**4. Test results** (exit status in brackets):

| Input | Result |
|---|---|
| `probe7 4` then `100 -200 300 7` | `probe7: 4 samples, total 207, mean 51.75` [0] |
| a 30-character name | `%7s` takes 7 characters; the rest stays in the stream and fails the count conversion: `sample count is not a number` [1]. No overflow. |
| count `abc` | `sample count is not a number` [1] |
| count 3, two samples | `sample 2 is missing or not a number` [1] |
| count 0 | `p: 0 samples` [0] |

The 30-character case shows the limit of `scanf` for interactive input: the program is safe
but the message is misleading, because the leftover characters are blamed on the next field.
Reading a whole line with `fgets` and converting with `strtoul` gives precise errors; the
chapter's `examples/format_io.c` shows that pattern.

---

## Exercise 7 — Printing in any base without a buffer

Source: `ex07_print_base.c`. Output:

```text
         0 in base  2: 0 | 0
         5 in base  2: 101 | 101
       255 in base 16: FF | FF
       255 in base  8: 377 | 377
   1000000 in base 10: 1000000 | 1000000
3735928559 in base 16: DEADBEEF | DEADBEEF
4294967295 in base  2: 11111111111111111111111111111111 | 11111111111111111111111111111111
```

1. **Recursive.** `value % base` yields the *least* significant digit, but printing must start
   with the most significant one. Recursing on `value / base` *before* printing reverses the
   order:

   ```c
   static void print_base_recursive(uint32_t value, unsigned base)
   {
       if (value >= base) {
           print_base_recursive(value / base, base);
       }
       putchar(digit_char(value % base));
   }
   ```

   The pending digits are stored in the call stack: each frame holds its own `value`, and
   prints its digit only after the deeper calls, which own the more significant digits, have
   returned. The stack is the buffer.

2. **Depth.** One call per digit. The most digits occur in base 2 for any value of at least
   $2^{31}$: 32 digits, so 32 nested calls. At 24 bytes per call that is
   $32 \times 24 = 768$ bytes, more than the whole 512-byte stack. Do not ship it there: the
   overflow would silently overwrite whatever lies below the stack. Even where it fits, a
   function whose stack use depends on its argument is hard to budget for; the iterative
   version costs a fixed, small amount.

3. **Iterative.** Find the weight of the most significant digit, then peel digits off from
   the top:

   ```c
   static void print_base_iterative(uint32_t value, unsigned base)
   {
       uint32_t weight = 1u;
       while (value / weight >= base) {
           weight *= base;
       }
       while (weight > 0u) {
           putchar(digit_char(value / weight));
           value %= weight;
           weight /= base;
       }
   }
   ```

4. **The overflow.** The natural way to write the first loop is
   `while (weight * base <= value)`. For base 2 and a value of at least $2^{31}$, `weight`
   reaches $2^{31}$ and `weight * base` is $2^{32}$, which wraps to 0 in 32-bit unsigned
   arithmetic. `0 <= value` is true, `weight` becomes 0, and the loop never ends. The version
   above tests `value / weight >= base` instead. Proof that its multiplication cannot wrap:
   the loop body runs only when `value / weight >= base`, which implies
   `weight * base <= value`, and `value` fits in 32 bits. The last test case,
   `UINT32_MAX` in base 2, exists to exercise exactly this.

5. For 0 the first loop does not run (`0 / 1 >= base` is false), `weight` stays 1, and one
   digit `0` is printed: the special case needs no special code.

---

## Exercise 8 — What will make do?

Produced by `ex08/decisions.sh`, which uses `make -n -W` on the Makefile as printed:

```text
(a) nothing changed:
      make: 'app' is up to date.
(b) sensor.h edited:
      cc -c main.c
      cc -c sensor.c
      cc main.o sensor.o filter.o -o app
(c) filter.h edited:
      cc -c main.c
      cc main.o sensor.o filter.o -o app
(d) filter.c edited:
      cc -c filter.c
      cc main.o sensor.o filter.o -o app
(e) sensor.o deleted:
      cc -c sensor.c
      cc main.o sensor.o filter.o -o app
(f) Makefile edited (flags changed):
      make: 'app' is up to date.
(g) a file named 'clean' exists, then 'make clean':
      make: 'clean' is up to date.
```

The reasoning is the same every time: walk the graph from `app`; a target is rebuilt if it is
missing or older than a prerequisite; rebuilding an object makes `app` older than it, so the
link always follows. In (b) both `main.o` and `sensor.o` list `sensor.h`. In (e) a missing
target is always rebuilt.

1. **The wrong rule** is `filter.o: filter.c`, revealed by (c): `filter.c` includes
   `filter.h`, but the rule does not say so. After an edit to `filter.h`, `main.o` is rebuilt
   against the new header while `filter.o` keeps the code compiled against the old one, and
   both are linked. If the edit changed a constant, a structure layout or a function's
   parameter types, the two halves of the program now disagree. No tool reports it: make was
   never told about the edge, the compiler is not run on `filter.c` (it is the compiler that
   would have complained about a prototype that no longer matches the definition), and the
   linker compares names, not types. The fix is `filter.o: filter.c filter.h`, or generated
   dependencies (exercise 10).

2. **The two weaknesses.**
   - (f) *Flags are not files.* The objects do not depend on the Makefile or on the command
     line, so changing `-O2` rebuilds nothing and the old objects are reused. Remedies:
     `make clean` after any flag change; better, a separate output directory per
     configuration, so that objects built with different flags never meet.
   - (g) *`clean` is not declared phony.* `clean` has no prerequisites, so once a file of
     that name exists it is "up to date" and the recipe never runs. Remedy: `.PHONY: clean`.

   Also worth noticing, though no scenario asked: the compiler is hard-coded as `cc` and
   there are no warning flags at all.

3. `-n` (print the commands, run nothing) and `-W FILE` (plan as if `FILE` had just been
   modified). For (b): `make -n -W sensor.h`. Unlike `touch`, this changes no timestamp, so it
   leaves the tree exactly as it was.

---

## Exercise 9 — The header that defines things

Fixed project: `sensor_project/`.

**1. First group: the compiler, while compiling `main.c`.**

```text
config.h:3:8: error: redefinition of 'struct limits'
config.h:8:10: error: redefinition of 'sample_rate_hz'
config.h:10:9: error: conflicting types for 'clamp'; have 'int16_t(int16_t,  struct limits)' {aka 'short int(short int,  struct limits)'}
```

`config.h` has no include guard. `main.c` includes it directly, and then again through
`sensor.h`, so the translation unit contains everything twice: the structure type, the object
and the function are each defined twice in one translation unit. (GCC words the third as
"conflicting types" because, after the first error, the second `struct limits` is a different
type; Clang says "redefinition of 'clamp'".) `sensor.c` includes only `sensor.h`, reaches
`config.h` once, and compiles.

**2. Smallest change: an include guard in `config.h`.** Next group: the linker.

```text
/usr/bin/ld: /tmp/ccXXXX.o:(.data+0x0): multiple definition of `sample_rate_hz'; /tmp/ccXXXX.o:(.data+0x0): first defined here
/usr/bin/ld: /tmp/ccXXXX.o: in function `clamp':
sensor.c:(.text+0x0): multiple definition of `clamp'; /tmp/ccXXXX.o:main.c:(.text+0x0): first defined here
```

A guard prevents a second copy *within one translation unit*. It cannot do anything across
translation units: `main.c` and `sensor.c` are preprocessed separately, each gets one copy,
and each object file therefore defines `sample_rate_hz` and `clamp`. Note that `struct limits`
causes no trouble: a type definition creates nothing in the object file.

**3. Restructure.**

| Was in `config.h` | Belongs | Why |
|---|---|---|
| `struct limits { ... };` | stays in `config.h`, guarded | Every user must see the complete type, and a type definition creates no object and no code. |
| `uint32_t sample_rate_hz = 1000;` | `extern uint32_t sample_rate_hz;` in `config.h`; the definition in `config.c` | One definition in the program; any number of declarations. |
| the body of `clamp` | prototype in `config.h`; the definition in `config.c` | Same rule for functions. (`static inline` in the header is the legitimate alternative for a function this small: each translation unit then gets a private copy.) |

`config.c` includes `config.h`, so the compiler checks the definitions against the
declarations. `sensor.h` no longer includes `config.h`: its own interface uses nothing from
it, so `sensor.c` includes it instead ("include what you use"). The build line gains
`config.c`.

**4. The remaining defect.** After step 3 the program prints:

```text
1000 at 1000 Hz
-1000 1000
```

The specification says doubling 20000 and limiting gives **+1000**. The fault is in
`clamp((int16_t)(raw * 2), l)`: `raw * 2` is computed as an `int` (promotion) and is 40000,
which is correct. The cast then narrows it to `int16_t` *before* the limit is applied: 40000
does not fit, and the result is $40000 - 65536 = -25536$, which clamps to −1000. Likewise
−40000 becomes +25536 and clamps to +1000. The cast was probably added to silence a
conversion warning, and it silenced the truth with it.

Fix: limit the wide value, then narrow. `clamp` now takes `int32_t`:

```c
int16_t clamp(int32_t v, struct limits l);
...
return clamp((int32_t)raw * 2, l);
```

The promise of `sensor_scale` is unchanged; only now it is kept. Output: `1000 -1000`. Notice
that no compiler flag could have found this: an explicit cast tells the compiler "I mean it".
Only a test with out-of-range inputs does, which is why `make test` in `sensor_project/`
checks exactly these two values.

**5. The target-only defect:** `printf("... %u Hz", sample_rate_hz)`. On the host `uint32_t`
is `unsigned int` and `%u` happens to match. With `arm-none-eabi-gcc`:

```text
main.c:7:20: error: format '%u' expects argument of type 'unsigned int', but argument 3 has type 'uint32_t' {aka 'long unsigned int'} [-Werror=format=]
```

Fix: `"%" PRIu32` from `<inttypes.h>`. (`%d` for the `int16_t` result is correct everywhere,
because the argument is promoted to `int`; the solution writes `PRId16` to state the intent.)

---

## Exercise 10 — A build policy for the fixed project

Model answer: `sensor_project/Makefile`. Other designs are acceptable if they meet the
requirements and you can defend them.

1. **Configurations.** `BUILD_TYPE ?= debug`, then an `ifeq` chain whose final branch is
   `$(error ...)`:

   ```console
   $ make BUILD_TYPE=fast
   Makefile:29: *** BUILD_TYPE must be 'debug' or 'release', not 'fast'.  Stop.
   ```

   Rejected: treating anything that is not `release` as debug. A typo (`relase`) would then
   silently ship a debug build.

2. **Never mixing objects.** `BUILD := build/$(BUILD_TYPE)`: each configuration owns a
   directory, so its objects cannot meet another configuration's and switching needs no clean.
   Rejected: one directory plus "remember to `make clean`", which depends on memory; and
   making every object depend on the Makefile, which catches edits to the file but not a
   variable given on the command line.

3. **Flags.**
   - `-Werror` in both. Release is what ships, and some warnings only exist at the release
     optimisation level (the chapter shows GCC finding an uninitialised variable at `-O2` and
     not at `-O0`). The cost: a compiler upgrade can break the build with a new warning. That
     is acceptable where the toolchain version is pinned; projects that distribute source to
     unknown compilers often make `-Werror` optional for that reason.
   - `-g` in both. Debug information lives in separate sections, does not alter the generated
     code and is not loaded onto a microcontroller. Without it, an address from a field
     failure cannot be turned back into a source line.
   - `-DNDEBUG` in release only, which removes `assert`. This is the debatable one. It is
     defensible when assertions are expensive, provided they have no side effects and the
     release configuration is the one that is tested. Keeping assertions in release is an
     equally respectable policy; what is not acceptable is never having decided.
   - The model answer also enables `-Wshadow -Wconversion -Wstrict-prototypes`, the
     repository's flag set for library code.

4. **Header dependencies.** `-MMD` makes the compiler write, next to each object, a `.d` file
   listing every header that source really included; `-MP` adds an empty rule per header so
   that deleting a header does not stop the build; `-include $(DEPS)` reads them back (the
   leading `-` ignores their absence on the first build, when everything is compiled anyway).
   Checked: `make -n -W include/sensor.h` recompiles `main.c` and `sensor.c` only;
   `-W include/config.h` recompiles all three sources. Rejected: listing headers by hand, the
   bug of exercise 8.

5. **Compiler and sanitizers.** Recipes use `$(CC)`, never a literal name, so
   `make CC=clang` works. `SAN=1` appends the sanitizer flags to both compile and link and
   appends `-san` to the build directory, giving a third, separate set of objects.

6. **`make test`** builds, runs the program and compares its output with the expected two
   lines, exiting non-zero on a mismatch so that a script or CI job can rely on the status.

7. **`make clean`** removes `build` and nothing else. Because every generated file lives
   under that one directory, clean is trivially complete and cannot touch a source file. All
   three non-file targets are declared `.PHONY`.

Verified: `make`, `make BUILD_TYPE=release`, and `make CC=clang SAN=1 BUILD_TYPE=release test`
all build without warnings and pass.

---

## Exercise 11 — Port from C++ to C11

Source: `ex11_port.c`. Output, identical to the C++ program's: `30 10.5`.

| C++ | C11 replacement |
|---|---|
| `<cstdint>`, `std::uint32_t` | `<stdint.h>`, `uint32_t`: C has no namespaces |
| built-in `bool`, `true` | `<stdbool.h>` |
| `struct Reading` used as the type name `Reading` | `struct reading` (or a `typedef`): tags have their own name space |
| default member initializers (`= 0`, `= false`) | none exist; zero the object where it is created (`calloc`, or `= {0}`) |
| reference parameter `Reading&` | pointer parameter `struct reading *`, call with `&r[0]`, access with `->` |
| two overloads of `scale` | two names: `reading_scale_factor`, `reading_scale_percent` |
| `new Reading[count]{}` | `calloc(COUNT, sizeof *r)` and a `NULL` check |
| `delete[] r` | `free(r)` |
| `static_cast<std::uint32_t>(i)` | `(uint32_t)i` |
| `std::cout << x` | `printf("%g", x)` |
| `const int count = 3` used as an array bound or constant | `enum { COUNT = 3 };` |
| `int main()` | `int main(void)` |

The overload resolution is worth a second look: in C++ `scale(r[1], 50)` silently selects the
`int` version and `scale(r[0], 1.5)` the `double` one. In C the caller must say which one is
meant, and a reviewer can see it.

1. **Allocation failure.** In C++ `new` throws `std::bad_alloc`; nothing catches it, so the
   program is terminated. In C `calloc` returns `NULL` and nothing else happens: if the
   program did not check, the next line would dereference a null pointer, which is undefined
   behaviour. The port checks, reports on `stderr` and returns `EXIT_FAILURE`.

2. **`%g`**: the shortest representation with up to six significant digits and no trailing
   zeros, so 30.0 prints as `30` and 10.5 as `10.5`. `%f` would print `30.000000 10.500000`.

3. **A variable-length array.** In C a `const int` object is not a constant expression, so
   `r[count]` has a size evaluated at run time and is allocated on the stack when the
   declaration is reached. The C++ author meant a fixed-size array. A variable-length array
   cannot have an initializer, makes stack use depend on a run-time value, and is an optional
   feature in C11; `-Wvla` reports every use. `enum { COUNT = 3 };` gives a true constant.

---

## Exercise 12 — Where does every object go?

Source: `ex12_sections.c`. GCC 13.3, `-O0`:

```text
0000000000000000 B a
0000000000000004 B b
0000000000000000 D c
0000000000000020 b d
0000000000000000 R e
0000000000000020 r f
0000000000000000 T fn
0000000000000020 D g
0000000000001020 d h.0
   text	   data	    bss	    dec	    hex	filename
    249	   4130	   1056	   5435	   153b	build/ex12_sections.o
```

**1. Symbol by symbol.**

| Name | `nm` | Section | Reason |
|---|---|---|---|
| `a` | `B` | `.bss` | Static storage, external linkage, no initializer: zero. |
| `b` | `B` | `.bss` | An explicit `= 0` is still zero, so no bytes need to be stored. |
| `c` | `D` | `.data` | Non-zero initial value: 4 bytes must be stored in the image. |
| `d` | `b` | `.bss` | Zero-initialised and `static`: local symbol. |
| `e` | `R` | `.rodata` | `const` with static storage and external linkage. |
| `f` | `r` | `.rodata` | `const` and `static`. |
| `g` | `D` | `.data` | One non-zero element makes the whole array initialised data. |
| `h` | `d` (as `h.0`) | `.data` | A `static` local has static storage duration: it is a file-lifetime object whose *name* is only visible inside `fn`. |
| `i` | absent | none | Automatic: a stack slot or a register, created at run time. |
| `fn` | `T` | `.text` | A function with external linkage. |

**2. Sizes.** Minimum `data` = `c` 4 + `g` 4096 + `h` 2 = **4102**. Minimum `bss` = `a` 4 +
`b` 4 + `d` 1024 = **1032**. Measured: 4130 and 1056. The difference is alignment padding,
and the addresses in the listing show it. In `.data`, `c` is at 0 and occupies 4 bytes, but
`g` starts at `0x20`: this compiler aligns large arrays to 32 bytes on x86-64, leaving 28
bytes unused. `h.0` follows at `0x1020`, so the section ends at `0x1022` = 4130. In `.bss`,
`a` and `b` occupy 0 to 8, `d` starts at `0x20` and ends at `0x420` = 1056.

**3. What "text" counts.** The default (Berkeley) format of `size` adds up every read-only
section that is loaded. `objdump -h` on this object gives `.text` 65 bytes, `.rodata` 96
(`e`, padding, then `f`), `.note.gnu.property` 32 and `.eh_frame` 56: $65 + 96 + 32 + 56 =
249$. So "text" means "what would go into flash besides initialised data", not "code".
`size -A` lists each section separately.

**4. The cost of `g`.** 4096 bytes of flash (the initial values, 4092 of them zero, are stored
in the image) *and* 4096 bytes of RAM (startup code copies them there). To pay no flash:

```c
uint32_t g[1024];          /* now .bss: zeroed by startup code, nothing stored */
void g_init(void) { g[0] = 1; }
```

The price is a few bytes of code and an ordering obligation: `g_init` must run before the
first use. If `g` is never written, the better change is `const`, which moves it to `.rodata`:
4096 bytes of flash, no RAM.

**5. `h`.** It needs a fixed address for the whole run, so it needs a symbol; it is local
because nothing outside `fn` can name it. The compiler invents a unique name so that a second
function's own `static uint16_t h` cannot collide: GCC writes `h.0`, Clang writes `fn.h`.

**6. At `-O2`** (GCC 13.3):

```text
0000000000000004 B a
0000000000000000 B b
0000000000001020 D c
0000000000000000 R e
0000000000000000 T fn
0000000000000020 D g
0000000000000000 d h.0
   text	   data	    bss	    dec	    hex	filename
     97	   4132	      8	   4237	   108d	ex12_sections.o
```

`d` and `f` are gone. `d` is `static` and only ever written, so no code anywhere can observe
it; `f[0]` is a known constant, 1, so the array is never needed. `h` must stay: its value
persists between calls. `a`, `b`, `c`, `e` and `g` must stay whatever the optimisation level,
because they have external linkage and another translation unit may use them. That is the
practical argument for `static` on everything that is not part of a module's interface: it
is what lets the compiler delete things. `bss` dropped from 1056 to 8.

**7. A second compiler.** Clang 18.1 at `-O0` reports text 193, data 4114, bss 1044 for the
same source: it aligns the arrays to 16 bytes instead of 32, orders the objects differently
and emits different code. Every object is in the same section with the same letter. Section
*membership* follows from the declarations; section *sizes* are a property of source plus
compiler, version, flags and target. A size budget must therefore be measured with the
toolchain and flags that produce the shipped image.
