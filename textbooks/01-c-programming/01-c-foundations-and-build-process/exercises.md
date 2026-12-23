---
id: tb-1-01-c-foundations-and-build-process-exercises
title: "Exercises — C foundations and the build process"
type: doc
domain: c
tags: [c, build-process, types, linker, make, printf, exercises]
updated: 2026-12-22
---

# 1.01 — C foundations and the build process: exercises

Twelve exercises for [chapter 1.01](README.md). Difficulty: ★ direct application of one idea ·
★★ needs a careful trace or a short program · ★★★ needs several ideas at once or a design
decision · ★★★★ open-ended, expect to consult the tools.

Rules that make the exercises worth doing:

- Write your answer down **before** you run anything. Predict-the-output exercises are worthless
  once the compiler has spoken.
- Unless an exercise says otherwise, "the host" is 64-bit Linux or macOS (LP64: `int` 32 bits,
  `long` and pointers 64 bits) and "the target" is a Cortex-M4 built with `arm-none-eabi-gcc`
  (ILP32: `int`, `long` and pointers 32 bits).
- Programs you write must compile without warnings under
  `-std=c11 -Wall -Wextra -Wpedantic -Werror`.
- Worked solutions exist, in a separate directory of this chapter. Open them only after you
  have committed to an answer.

---

## Exercise 1 ★ — Who is speaking? (concept)

Each line below was printed during a build or a run of a small C project. For each one, name
what produced it: the preprocessor, the compiler proper, the assembler, the linker, `make`, or
the running program. Then state the first thing you would check.

```text
(a) main.c:3:10: fatal error: adc_scale.h: No such file or directory
(b) main.c:12:5: error: expected ';' before 'return'
(c) /usr/bin/ld: main.o: in function `main': main.c:(.text+0x67): undefined reference to `adc_counts_to_mv'
(d) main.c:9:20: warning: format '%d' expects argument of type 'int', but argument 2 has type 'uint64_t'
(e) /usr/bin/ld: log.o:(.data+0x0): multiple definition of `tx_count'; uart.o:(.data+0x0): first defined here
(f) make: *** No rule to make target 'adc_scale.h', needed by 'build/main.o'.  Stop.
(g) main.c:5:2: error: #error "F_CPU must be defined"
(h) main.c:21:15: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
```

Finally: which of these eight could still appear if every `.c` file compiled without a single
diagnostic? Explain why in one sentence each.

---

## Exercise 2 ★ — Predict the output (predict-the-output)

Without compiling, write down the two lines this program prints. For each of `r1` … `r6` write
the fully parenthesised expression the compiler actually evaluates, and say how many times
`probe` is called in total.

```c
#include <stdio.h>

static int hits;

static int probe(int v)
{
    hits++;
    return v;
}

int main(void)
{
    unsigned flags = 0x06u;
    int a = 5;
    int b = 0;

    unsigned r1 = flags & 0x04u == 0x04u;
    unsigned r2 = 1u << 2 + 1;
    int r3 = b != 0 && probe(a / b);
    int r4 = probe(0) || probe(7) || probe(9);
    int r5 = hits;
    int r6 = (a++, a + b);

    printf("%u %u %d %d %d %d\n", r1, r2, r3, r4, r5, r6);
    printf("%d %d %d\n", 7 / 2, -7 / 2, -7 % 2);
    return 0;
}
```

Then answer: this program does not compile under the chapter's flags. Which two lines are
rejected, by which warning option, and what did the author of each line almost certainly mean?

---

## Exercise 3 ★★ — Types and literals on two machines (concept)

Give the value or type asked for, once for the host (LP64, plain `char` signed) and once for
the target (ILP32, Arm EABI). Where the two agree, say so and say why they must.

| | Expression | Asked for |
|---|---|---|
| (a) | `sizeof(long)` | value |
| (b) | `sizeof('A')` | value |
| (c) | `2147483648` | type of the constant |
| (d) | `(uint8_t)(250 + 10)` | value |
| (e) | `(uint8_t)250 + (uint8_t)10` | value and type |
| (f) | `-1 < 1u` | value |
| (g) | `3.0f * 2` and `3.0f * 2.0` | type of each product |
| (h) | `char c = 200;` then `c == 200` | value |

For (f) and (h), also name the warning option that reports the problem.

---

## Exercise 4 ★★ — Read three symbol tables (analysis)

A colleague compiled three files with `cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -c`.
All three compiled without a diagnostic. `nm` prints:

```text
main.o:
                 U init_uart
                 U log_write
0000000000000000 T main
                 U tx_count
uart.o:
000000000000002e T init_uart
                 U ring_put
0000000000000000 b rx_buf
0000000000000000 t send_byte
0000000000000000 D tx_count
log.o:
0000000000000022 T log_write
0000000000000000 t send_byte
0000000000000000 D tx_count
```

Answer from the listing alone:

1. Which symbols can other object files refer to, and which can they not?
2. `send_byte` appears in two object files. Is that a problem? Why or why not?
3. What do you know about `rx_buf` (linkage, initial value, section), and what do you *not*
   know about it?
4. Write one C declaration that could have produced the line `D tx_count`. What would the
   line look like if the initial value were zero?
5. The colleague now runs `cc main.o uart.o log.o -o app`. List every error the linker will
   report. For each, say which of the three source files you would open and what you expect to
   find.
6. Describe the smallest set of source changes after which the program links, and state where
   the declaration of `tx_count` should live afterwards.

---

## Exercise 5 ★★ — Rounding division and a unit conversion (implementation)

The worked example rounds an unsigned quotient by adding half the divisor. That trick is wrong
for negative numerators.

1. Show with one worked number why `(num + den / 2) / den` gives the wrong result for a
   negative `num`.
2. Implement

   ```c
   int32_t div_round_nearest(int32_t num, int32_t den);
   ```

   for `den > 0`, rounding to the nearest integer with halves rounded away from zero. State,
   as a comment, the range of `num` for which your function cannot overflow.
3. Using it, implement

   ```c
   int32_t centi_c_to_centi_f(int32_t centi_c);
   ```

   which converts hundredths of a degree Celsius to hundredths of a degree Fahrenheit using
   integer arithmetic only ($F = C \cdot 9 / 5 + 32$). State the valid input range.
4. Write a `main` that checks both functions and exits with status 0 only if every check
   passes. Your checks must include: `5/2`, `-5/2`, `7/2`, `-7/2`, `1/3`, `2/3`, `-2/3`,
   `0/7`; and the temperatures 0.00, 100.00, −40.00, 37.00, 0.01, −0.01 and −273.15 °C.
5. Print −273.15 °C in Fahrenheit as a decimal number with two digits after the point, using
   integers only. Explain what goes wrong with the obvious `"%d.%02d"` for a value such as
   −0.50.

Build and run it with the sanitizers enabled as well.

---

## Exercise 6 ★★ — The statistics program (debugging)

This program is meant to read a sensor name, a sample count and that many samples, then print
the total and the mean. It is wrong in at least eight ways.

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint32_t sample_count;
    int64_t total = 0;
    char name[8];

    printf("Sensor name: ");
    scanf("%s", name);
    printf("How many samples? ");
    scanf("%d", sample_count);
    for (uint32_t i = 0; i < sample_count; i++) {
        int16_t v;
        scanf("%d", &v);
        total += v;
    }
    printf("\n%s: %d samples, total %d, mean %f\n", name, sample_count, total,
           total / sample_count);
    return 0;
}
```

1. **Before compiling**, list every defect you can find. For each: what the standard says
   happens, and what you would plausibly observe on the host.
2. Compile it with the chapter's flags using GCC and, if you have it, Clang. Which of your
   defects did the compilers report, and which did neither report? What does that tell you
   about relying on `-Wall -Wextra`?
3. Write a corrected version. It must reject a missing or non-numeric count or sample with a
   message on `stderr` and a non-zero exit status, must not overflow `name` whatever is typed,
   and must behave sensibly for a count of 0.
4. Test it with: valid input; a 30-character name; a count of `abc`; a count of 3 followed by
   only two samples; a count of 0.

---

## Exercise 7 ★★★ — Printing in any base without a buffer (implementation)

Write a function that prints an unsigned 32-bit value in any base from 2 to 16, most
significant digit first, using only `putchar`. No array, no `printf` inside the function.

1. Write it recursively: `void print_base_recursive(uint32_t value, unsigned base);`.
   Explain in two sentences where the digits are "stored" while they wait to be printed.
2. What is the maximum recursion depth, and for which input? If each call costs 24 bytes of
   stack, how much stack does the worst case need? Would you ship this function in a task
   with a 512-byte stack?
3. Write `print_base_iterative` with the same behaviour, still without an array, using a
   constant amount of stack.
4. Your iterative version very likely contains a multiplication. Find the input for which a
   naive version of it overflows 32 bits, and prove that yours does not.
5. Test both with at least: 0 in base 2; 255 in bases 8 and 16; 1 000 000 in base 10;
   3 735 928 559 in base 16; `UINT32_MAX` in base 2. The two functions must agree on every
   input.

---

## Exercise 8 ★★ — What will make do? (analysis)

A project consists of `main.c` (includes `sensor.h` and `filter.h`), `sensor.c` (includes
`sensor.h`) and `filter.c` (includes `filter.h`), with this Makefile:

```make
app: main.o sensor.o filter.o
	cc main.o sensor.o filter.o -o app

main.o: main.c sensor.h filter.h
	cc -c main.c

sensor.o: sensor.c sensor.h
	cc -c sensor.c

filter.o: filter.c
	cc -c filter.c

clean:
	rm -f app *.o
```

Everything has just been built successfully. For each scenario, taken independently from that
state, write the exact commands `make` runs, in order, or the message it prints.

- (a) Nothing is changed; `make`.
- (b) `sensor.h` is edited; `make`.
- (c) `filter.h` is edited; `make`.
- (d) `filter.c` is edited; `make`.
- (e) `sensor.o` is deleted; `make`.
- (f) The Makefile is edited so that every compile command gains `-O2`; `make`.
- (g) Someone creates an empty file named `clean` in the directory; `make clean`.

Then:

1. One scenario reveals a rule that is wrong. Which rule, what is the consequence for the
   program that is linked, and why does no tool report it?
2. Two more scenarios reveal weaknesses that are not about a single rule. Name each weakness
   and give the usual remedy.
3. Name the two `make` options that, combined, let you answer (b), (c) and (d) without editing
   any file, and write the command line for (b).

---

## Exercise 9 ★★★ — The header that defines things (debugging)

A small project fails to build. The four files, complete:

```c
/* config.h */
#include <stdint.h>

struct limits {
    int16_t lo;
    int16_t hi;
};

uint32_t sample_rate_hz = 1000;

int16_t clamp(int16_t v, struct limits l)
{
    if (v < l.lo) { return l.lo; }
    if (v > l.hi) { return l.hi; }
    return v;
}
```

```c
/* sensor.h */
#ifndef SENSOR_H
#define SENSOR_H
#include "config.h"

int16_t sensor_scale(int16_t raw);
#endif
```

```c
/* sensor.c */
#include "sensor.h"

int16_t sensor_scale(int16_t raw)
{
    struct limits l = {-1000, 1000};
    return clamp((int16_t)(raw * 2), l);
}
```

```c
/* main.c */
#include <stdio.h>
#include "config.h"
#include "sensor.h"

int main(void)
{
    printf("%d at %u Hz\n", sensor_scale(700), sample_rate_hz);
    printf("%d %d\n", sensor_scale(20000), sensor_scale(-20000));
    return 0;
}
```

It is built with `cc -std=c11 -Wall -Wextra -Wpedantic -Werror main.c sensor.c -o app`.
`sensor_scale` is specified as: "double the raw sample and limit the result to −1000 … 1000".

1. Predict the first group of errors: which stage reports them, for which file, and why does
   `sensor.c` not suffer from them?
2. Apply the smallest change that removes that first group and nothing else. Predict the next
   group of errors: which stage, which symbols, and why did the change not prevent them?
3. Restructure the project so that it builds cleanly. State, for each of the three things
   `config.h` contained, where it belongs afterwards and why.
4. The program now runs. Is its output what the specification asks for? Find the remaining
   defect, explain the arithmetic that produces the wrong number, and fix it without changing
   what `sensor_scale` promises.
5. One more defect is invisible on the host and stops the build for the target. Find it, name
   the compiler message you would get from `arm-none-eabi-gcc`, and fix it portably.

---

## Exercise 10 ★★★ — A build policy for the fixed project (design)

Take your fixed project from exercise 9, arranged as `src/*.c` and `include/*.h`, and write its
Makefile. This is a design exercise: there are several acceptable answers, and you must
justify yours.

Requirements:

1. Two configurations, `debug` and `release`, selected with one variable on the command line.
   Debug is the default. An unknown configuration name must stop the build with a clear
   message, not silently build something.
2. Objects of different configurations must never be linked together, and switching
   configuration must not require `make clean`.
3. Both configurations use `-std=c11 -Wall -Wextra -Wpedantic -Werror`. Decide whether
   `-Werror`, `-g` and assertions (`NDEBUG`) belong in the release configuration, and defend
   each decision.
4. Editing any header must rebuild exactly the sources that include it, without anyone
   maintaining a list of headers in the Makefile.
5. The compiler must be replaceable from the command line, and a sanitizer build must be
   available as a third, separate set of objects.
6. `make test` builds and runs the program and fails if its output is not the expected one.
7. `make clean` removes everything the Makefile created and nothing else.

Deliver the Makefile and, for each requirement, one or two sentences on how your design meets
it and what alternative you rejected.

---

## Exercise 11 ★★ — Port from C++ to C11 (implementation)

Port this C++ program to C11. The C program must print exactly what the C++ program prints,
compile under the chapter's flags, and be clean under the sanitizers.

```cpp
#include <cstdint>
#include <iostream>

struct Reading {
    std::uint32_t id = 0;
    double celsius = 0.0;
    bool valid = false;
};

void scale(Reading& r, double factor) { r.celsius *= factor; }
void scale(Reading& r, int percent)   { r.celsius = r.celsius * percent / 100; }

int main()
{
    const int count = 3;
    Reading* r = new Reading[count]{};
    for (int i = 0; i < count; i++) {
        r[i].id = static_cast<std::uint32_t>(i);
        r[i].celsius = 20.0 + i;
        r[i].valid = true;
    }
    scale(r[0], 1.5);
    scale(r[1], 50);
    std::cout << r[0].celsius << ' ' << r[1].celsius << '\n';
    delete[] r;
    return 0;
}
```

Alongside the code, list every C++ feature you had to replace and what replaced it (there are
at least seven), and answer:

1. What happens in the C++ program if the allocation fails, and what happens in yours?
2. Which `printf` conversion reproduces what `std::cout` does with a `double` by default?
3. `const int count = 3;` followed by `struct reading r[count];` at block scope compiles in
   C11. What kind of array is that, and why is it not what the C++ author meant?

---

## Exercise 12 ★★★★ — Where does every object go? (analysis)

This file is compiled for the host with `cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -c`.
It has no `main`; only the object file is examined.

```c
#include <stdint.h>

uint32_t a;
uint32_t b = 0;
uint32_t c = 7;
static uint32_t d[256];
const uint32_t e = 9;
static const uint8_t f[64] = {1};
uint32_t g[1024] = {1};

void fn(void)
{
    static uint16_t h = 3;
    uint32_t i = 5;

    h += (uint16_t)i;
    d[0] = (uint32_t)h + f[0];
}
```

1. For each of `a` … `i` and for `fn`: does it appear in the output of `nm`? With which
   letter? In which section does it live? Justify each answer from the declaration.
2. From the object sizes alone, compute the smallest values the `data` and `bss` columns of
   `size` can show. Then run `size`. If the real numbers are larger than your minimum, explain
   where the difference comes from.
3. The `text` column is much larger than the machine code of `fn`. What else does `size` count
   as "text"?
4. On a microcontroller, how many bytes of flash and how many bytes of RAM does `g` cost?
   Change its declaration and initialisation so that it costs no flash for data, and state
   what you pay instead.
5. `h` is declared inside `fn`. Why does it appear in the symbol table at all, and why might
   its name there differ from `h`?
6. Compile the file again with `-O2`. Predict which symbols could legitimately disappear or
   move, and check.
7. Repeat question 2 with a second compiler if you have one. The sections agree; the sizes
   may not. What does that tell you about treating `size` output as a property of the source?
