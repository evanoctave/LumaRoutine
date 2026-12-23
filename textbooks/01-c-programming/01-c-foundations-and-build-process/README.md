---
id: tb-1-01-c-foundations-and-build-process
title: C foundations and the build process
type: chapter
domain: c
tags: [c, build-process, compiler, linker, make, types, stdint, printf, toolchain]
difficulty: 2
status: draft
prerequisites: []
next: [tb-1-02-pointers-arrays-strings]
verified: "examples, exercise solutions and lab (skeleton fails, reference passes) built with gcc 13.3 and clang 18.1 under -std=c11 -Wall -Wextra -Wpedantic -Werror on Linux x86-64 and run, also under -fsanitize=address,undefined; battmon/adc_scale.c and solutions/ex03_types.c compiled (not run) with arm-none-eabi-gcc 13.2 for Cortex-M4; all printed outputs pasted from those runs; not built on macOS; not hardware-tested"
updated: 2026-12-22
---

# 1.01 — C foundations and the build process

> **Why this matters** Every firmware image and every systems program comes out of the same
> four-stage pipeline, and a large share of real C bugs trace back to a rule in this chapter:
> a type narrower than you assumed, a declaration that disagrees with its definition, a format
> string that lies about its arguments, an object file that was not rebuilt. With the model
> built here you can read any compiler or linker message and know which stage is speaking,
> what it knew at that moment, and what to change.

## Learning objectives

After this chapter you can:

- stop the compiler after each translation stage (`-E`, `-S`, `-c`) and read the result with
  `nm`, `objdump -d -r` and `size`;
- split a program into headers and sources so that every external name has one definition;
- choose integer types by required range and state what the standard guarantees;
- evaluate expressions with precedence traps, short-circuit operators, division and shifts;
- state the initial value of any object from how it was declared;
- write `printf`/`scanf` calls that are correct on every platform;
- justify `-std=c11 -Wall -Wextra -Wpedantic -Werror` and read a diagnostic;
- write a Makefile with a pattern rule and predict what `make` runs after an edit;
- replace the C++ habits that do not carry over to C.

## Prerequisites and where this leads

You need a shell, a C compiler (`cc`: GCC on Linux, Clang on macOS), `make`, and the
programming experience of a data-structures course. C++ experience is assumed and addressed
in section 11. This chapter opens Part 1 and introduces topics that later chapters develop:

- pointers and arrays: [1.02](../02-pointers-arrays-strings/README.md); where objects live:
  [1.03](../03-memory-model-stack-heap-static/README.md);
- integer conversions and undefined behaviour in full:
  [1.07](../07-undefined-behavior-and-integer-rules/README.md);
- macros, `static`, `extern`, `const`, `volatile`:
  [1.08](../08-preprocessor-linkage-and-qualifiers/README.md);
- object files and linker scripts:
  [3.07](../../03-machine-level/07-linkers-loaders-and-object-files/README.md); Make in depth
  and CMake: [3.08](../../03-machine-level/08-build-systems-make-and-cmake/README.md);
- what must happen before `main` on a microcontroller:
  [4.02](../../04-embedded-systems/02-bare-metal-programming-and-startup/README.md).

## 1. Why C, and what "a C implementation" is

C is a thin, predictable layer over the machine. An assignment becomes a load and a store, a
call becomes a branch and a return, a `struct` is its members in order. There is no hidden
runtime: no garbage collector, no exceptions, no allocation behind your back. A C function
can run as soon as a stack pointer is set, which is why reset handlers, bootloaders, interrupt
handlers and kernels are written in it. Every microcontroller vendor ships a C compiler and C
headers describing the registers, and every operating system exposes its interface as C
functions.

The C standard (this repository uses C11, ISO/IEC 9899:2011) does not describe GCC. It
describes an abstract *implementation*: a compiler, a library and the conventions of one
target, taken together. There are two kinds:

| | Hosted | Freestanding |
|---|---|---|
| Typical target | a program under Linux or macOS | bare-metal firmware, a kernel |
| Program start | `int main(void)` or `int main(int argc, char *argv[])` | implementation-defined; often a reset handler that calls `main` |
| Library | the complete standard library | only headers that need no runtime: `<float.h>`, `<iso646.h>`, `<limits.h>`, `<stdalign.h>`, `<stdarg.h>`, `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`, `<stdnoreturn.h>` |
| GCC/Clang | default | `-ffreestanding` |

An embedded toolchain is a freestanding compiler plus a small C library (newlib, picolibc):
`printf` exists, but prints nothing until you supply the function that sends one character
to a UART (chapter 4.02).

The standard leaves some behaviour open and classifies how:

- **implementation-defined**: the implementation chooses and documents it (the size of `int`,
  whether plain `char` is signed);
- **unspecified**: one of several allowed outcomes, undocumented (the order in which function
  arguments are evaluated);
- **undefined**: no requirement at all (signed overflow, reading outside an array); the
  compiler may assume it never happens.

Chapter 1.07 treats them systematically.

## 2. The translation pipeline: from text to executable

`cc main.c adc_scale.c -o battmon` looks like one step. It is four programs run by a *driver*
(the `cc` command itself), each with a different view of your code.

```mermaid
flowchart LR
    SRC["main.c<br/>plus every header it includes"] -->|"1 preprocess<br/>cc -E"| I["main.i<br/>translation unit"]
    I -->|"2 compile<br/>cc -S"| S["main.s<br/>assembly text"]
    S -->|"3 assemble<br/>cc -c"| O["main.o<br/>relocatable object"]
    O --> LD(["4 link"])
    O2["adc_scale.o"] --> LD
    LIB["C library<br/>printf, scanf ..."] --> LD
    LD --> EXE["battmon<br/>executable"]
```

| Stage | Stop after it | Input → output | What it knows | Typical errors |
|---|---|---|---|---|
| Preprocess | `cc -E` | `.c` + headers → `.i` | text and macros, no types | `No such file or directory` |
| Compile | `cc -S` | `.i` → `.s` | one translation unit, fully typed | syntax and type errors, nearly all warnings |
| Assemble | `cc -c` | `.s` → `.o` | instructions, symbol names | rare |
| Link | (none) | `.o` + libraries → executable | names and addresses, no types | `undefined reference`, `multiple definition` |

**Preprocessing** is text substitution. `#include` pastes a file in place, `#define` replaces
tokens, `#if` keeps or drops lines, comments disappear. The result is one *translation unit*:
a single stream of C with nothing left to look up (39 lines of `main.c` become 968 in the
worked example). Macro names do not survive: `VREF_MV` is simply `3300u` from here on.

**Compilation** parses the translation unit, checks types, optimises and emits assembly for
the target. The compiler sees one translation unit at a time and never looks into another
`.c` file. All it knows about `adc_counts_to_mv` while compiling `main.c` is the declaration
the header pasted in: enough to check the call and emit `call adc_counts_to_mv`, but the
function's address is unknown.

**Assembling** produces a *relocatable object file* (ELF on Linux and embedded targets,
Mach-O on macOS) containing:

- **sections**: `.text` (code), `.rodata` (constants), `.data` (variables with a non-zero
  initial value), `.bss` (variables that start at zero; only a size is recorded, so it takes
  no space in the file);
- a **symbol table**: each *symbol* is a name bound to a section and offset, or marked
  undefined, meaning "used here, provided elsewhere";
- **relocations**: records saying "at offset X, insert the address of symbol Y by rule R",
  one for every place whose final address was unknown.

**Linking** combines objects and libraries. *Symbol resolution* matches every undefined
symbol with exactly one definition; *layout* merges sections and assigns addresses;
*relocation* patches each recorded site. On a PC defaults decide the layout; on a
microcontroller a linker script does, because code must land in flash and variables in RAM.

`nm` prints a symbol table, one letter per symbol:

| Letter | Meaning | Comes from |
|---|---|---|
| `T` / `t` | defined in `.text` | a function |
| `D` / `d` | defined in `.data` | a variable with a non-zero initializer |
| `B` / `b` | defined in `.bss` | a variable that starts at zero |
| `R` / `r` | defined in read-only data | a `const` object |
| `U` | undefined here | a use of something defined elsewhere |

Upper case means global (visible to other object files); lower case means local, which is
what `static` at file scope produces.

```mermaid
flowchart LR
    subgraph MO["main.o"]
        M1["T main"]
        M2["U adc_counts_to_mv"]
        M3["U battery_percent"]
        M4["U adc_conversions"]
        M5["U printf"]
    end
    subgraph AO["adc_scale.o"]
        A1["T adc_counts_to_mv"]
        A2["T battery_percent"]
        A3["B adc_conversions"]
        A4["t div_round (local, invisible to main.o)"]
    end
    subgraph LC["C library"]
        L1["T printf"]
    end
    M2 --> A1
    M3 --> A2
    M4 --> A3
    M5 --> L1
```

An undefined symbol with no arrow is an `undefined reference`; two definitions competing for
one arrow are a `multiple definition`. The linker matches **names only**: it has no idea what
type either side believed the symbol had.

## 3. Declarations, definitions and headers

A **declaration** tells the compiler that a name exists and what its type is. A
**definition** also creates the thing: storage for an object, a body for a function.

| Code at file scope | Kind |
|---|---|
| `extern uint32_t adc_conversions;` | declaration of an object |
| `uint32_t adc_conversions;` | definition (reserves 4 bytes) |
| `uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv);` | declaration (a *prototype*) |
| `uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv) { ... }` | definition |
| `struct point { int32_t x; int32_t y; };` | defines a *type*; creates no object |

C's one-definition rule: in the whole program, each object or function with external linkage
that is used has **exactly one** definition and any number of agreeing declarations. No tool
enforces all of it. The compiler sees one translation unit; the linker compares names without
types. If `main.c` declares `int scale(int)` and `scale.c` defines `long scale(long)`, both
compile, the program links, and the behaviour is undefined.

Headers close that gap. `adc_scale.h` holds the declarations (the interface).
`adc_scale.c` includes it and holds the definitions, which lets the compiler compare the two.
Every user includes the header and nothing else from the module.

```c
/* examples/battmon/adc_scale.h (excerpt) */
#ifndef ADC_SCALE_H
#define ADC_SCALE_H

#include <stdint.h> /* a header includes what it uses, so it can be included first anywhere */

extern uint32_t adc_conversions;
uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv);

#endif /* ADC_SCALE_H */
```

The `#ifndef`/`#define`/`#endif` wrapper is an **include guard**. If a translation unit
reaches the header twice (directly and through another header) the second copy is skipped, so
a type is never defined twice *in one translation unit*. A guard does nothing across
translation units: each `.c` file that includes the header gets its own copy. That is the
intent for declarations, and the reason a *definition* in a header fails: put
`int count = 0;` in a header included by two sources and both object files define `count`;
the linker reports `multiple definition`. A header may contain declarations, type
definitions, macros and `static inline` functions, never object definitions or ordinary
function definitions.

`static` at file scope gives a name *internal linkage*: private to its translation unit,
lower case in `nm`, unable to clash with another file's name (chapter 1.08). A file-scope
`int x;` without an initializer is a *tentative definition*; older compilers merged
duplicates across files silently, and GCC 10 and Clang 11 stopped (`-fno-common`), so old
projects often fail to link after a compiler upgrade.

## 4. Types: what the standard guarantees

### 4.1 Integer types

The standard fixes minimum ranges, not sizes: an $N$-bit signed type holds at least
$-(2^{N-1}-1) \ldots 2^{N-1}-1$, an unsigned one $0 \ldots 2^N-1$.

| Type | Guaranteed minimum | Cortex-M (ILP32) | Linux/macOS 64-bit (LP64) | Arduino Uno (AVR) |
|---|---|---|---|---|
| `char` | 8 bits | 8 | 8 | 8 |
| `short` | 16 bits, $\pm 32\,767$ | 16 | 16 | 16 |
| `int` | 16 bits, $\pm 32\,767$ | 32 | 32 | **16** |
| `long` | 32 bits, $\pm 2\,147\,483\,647$ | **32** | **64** | 32 |
| `long long` | 64 bits, $\pm (2^{63}-1)$ | 64 | 64 | 64 |
| pointer | (not an integer) | 32 | 64 | 16 |

So `int ms = 40000;` is correct on your laptop and overflows on the Uno, and `long` changes
size between the STM32 and the Linux host you test on. (The minimum magnitude is $2^{N-1}-1$
because C11 still permits non-two's-complement machines; every implementation you will meet
is two's complement, and C23 requires it.)

### 4.2 Fixed-width types from `<stdint.h>`

`<stdint.h>` names types by what you need from them. `int8_t`, `int16_t`, `int32_t`,
`int64_t` and their `uint` counterparts have exactly that many bits, two's complement, no
padding. `int_least16_t` and `int_fast16_t` are at least that wide, `uintptr_t` can hold a
pointer, and limits are macros such as `UINT32_MAX`.

Firmware uses the exact-width types because what it describes has an exact width: a 32-bit
register, a 16-bit packet field, a buffer whose RAM cost must be known. The same source then
means the same thing on an 8-bit AVR, a Cortex-M and the 64-bit host that runs your unit
tests. Plain `int` remains reasonable for a small loop counter or a status code.

One trap is named here and explained in chapter 1.07: operands narrower than `int` are
*promoted* to `int` before arithmetic. With `uint8_t a = 200, b = 100;` the expression
`a + b` is the `int` 300, not 44; the wrap happens only when the result is stored back into a
`uint8_t`.

### 4.3 `char`, `bool`, `size_t`

`char`, `signed char` and `unsigned char` are three distinct types. Whether plain `char` is
signed is implementation-defined: signed on x86 and on Apple's arm64 platforms, unsigned in
the Arm EABI used by Cortex-M toolchains and Linux on Arm. Use `char` for text only and
`uint8_t` for bytes. A character constant such as `'A'` has type `int`.

`bool` comes from `<stdbool.h>` (the underlying type is `_Bool`). Conversion to `bool` asks
"is it non-zero?", so `(bool)0x100` is 1 while `(uint8_t)0x100` is 0. Comparison and logical
operators yield an `int` that is 0 or 1.

`size_t` is the unsigned type `sizeof` yields, wide enough for the size of any object; use it
for sizes, counts and indices and print it with `%zu`. `ptrdiff_t` is the signed type of a
pointer difference (`%td`). Because `size_t` is unsigned, `i >= 0` is always true for a
`size_t i`: a countdown loop written that way never ends.

### 4.4 Floating point

`float` is IEEE-754 single precision (about 6 reliable decimal digits) and `double` is double
precision (15). Values are binary fractions, so 0.1 has no exact representation and
`0.1 + 0.2 == 0.3` is false: compare with a tolerance.

The firmware point: the Cortex-M4F has a single-precision FPU only. An unsuffixed constant is
a `double`, so `v * 3.3` converts `v` to `double` and calls slow software routines that add
kilobytes of code, where `v * 3.3f` is one hardware instruction. Write the `f` and enable
`-Wdouble-promotion`. Often integers in a smaller unit (millivolts, not volts) are the better
design; the worked example uses that.

### 4.5 Literals and suffixes

| Literal | Type | Note |
|---|---|---|
| `42` | `int` | unsuffixed decimal: first of `int`, `long`, `long long` that fits |
| `2147483648` | `long` (LP64), `long long` (ILP32) | too big for a 32-bit `int` |
| `0x80000000` | `unsigned int` | hex and octal may also become unsigned |
| `42u`, `42UL`, `42ULL` | unsigned variants | |
| `010` | `int`, value 8 | a leading zero means octal |
| `3.3` / `3.3f` | `double` / `float` | |

Put `u` on constants used in unsigned arithmetic or shifts: `1u << 31` is well defined,
`1 << 31` overflows a 32-bit `int` and is undefined. For a constant of a specific width use
the macros `UINT32_C(...)` and `UINT64_C(...)`. [`examples/types_tour.c`](examples/types_tour.c)
prints sizes, ranges and literal types for the machine it runs on.

## 5. Operators and expressions

Precedence decides how an expression is *grouped*. From tightest to loosest:

| Level | Operators |
|---|---|
| 1 | postfix `()` `[]` `.` `->` `++` `--` |
| 2 | unary `!` `~` `++` `--` `+` `-` `*` `&` `sizeof` `(type)` |
| 3, 4 | `*` `/` `%` then `+` `-` |
| 5 | `<<` `>>` |
| 6, 7 | `<` `<=` `>` `>=` then `==` `!=` |
| 8, 9, 10 | `&` then `^` then <code>&#124;</code> |
| 11, 12 | `&&` then <code>&#124;&#124;</code> |
| 13, 14, 15 | `?:` then assignments then `,` |

Two rows cause most of the damage in firmware:

- **Bitwise operators bind looser than comparisons.** `status & MASK == 0` means
  `status & (MASK == 0)`: with a non-zero mask, `status & 0`, always false.
- **Shifts bind looser than `+` and `-`.** `1u << n + 1` means `1u << (n + 1)`.

The cure: parenthesise every bitwise or shift subexpression that is mixed with any other
operator. `-Wparentheses` (part of `-Wall`) reports both traps.

**Precedence is not order of evaluation.** Grouping says which operands belong to which
operator, not which is computed first. Only `&&`, `||`, `?:` and the comma operator guarantee
left-to-right evaluation. For everything else, including function arguments, the order is
unspecified. [`examples/eval_order.c`](examples/eval_order.c) calls a counter function three
times inside one `printf`:

```text
gcc 13.3:   three calls as arguments of one printf: 3 2 1
clang 18.1: three calls as arguments of one printf: 1 2 3
```

Both are correct. Modifying one object twice in an expression without such an operator in
between (`i = i++ + 1`) is undefined. Keep side effects in separate statements.

**Short-circuit evaluation.** `a && b` evaluates `b` only if `a` is non-zero; `a || b` only
if `a` is zero. That makes guards safe: in `den != 0 && num / den > 2` the division cannot
run with a zero divisor. `&` and `|` are different operators: they evaluate both operands and
work bit by bit, so `1 & 2` is 0 while `1 && 2` is 1.

**The comma operator** evaluates its left operand, discards the value, then yields the right
one. Its home is the `for` header: `for (lo = 0, hi = 9; lo < hi; lo++, hi--)`. The commas
between function arguments are punctuation, not this operator.

**`sizeof`** is an operator evaluated by the compiler, not a function. `sizeof expr` or
`sizeof(type)` yields a `size_t`, and the operand is not evaluated: `sizeof(f())` never calls
`f`. The idiom `sizeof *p` stays correct when the type of `p` changes.

**Division and shifts.** Integer division truncates toward zero (`-7 / 2` is `-3`) and the
remainder takes the sign of the dividend (`-7 % 2` is `-1`); dividing by zero is undefined.
Shifting by a negative count, or by at least the width of the promoted left operand, is
undefined, as is left-shifting a negative value; right-shifting one is
implementation-defined. Do bit work on unsigned types
([chapter 1.06](../06-bit-manipulation/README.md)). And when a signed and an unsigned operand
of the same width meet, the signed one is converted: `-1 < 1u` is false (`-Wsign-compare`, in
`-Wextra`). [`examples/operators.c`](examples/operators.c) demonstrates all of this.

## 6. Control flow and functions

`if`, `while`, `do … while` and `for` work as in C++. A condition is any scalar value
compared against zero.

### 6.1 `switch` and fall-through

`switch (x)` jumps to the `case` label whose constant equals `x` and then executes straight
down. A label is only an entry point: it does not end the code above it. Execution leaves at
a `break` or `return`, never at the next label.

```c
/* examples/control_flow.c (excerpt) */
static void power_up_from(unsigned stage)
{
    switch (stage) {
    case 0:
        printf("  enable 3V3 rail\n");
        /* fall through */
    case 1:
        printf("  release sensor reset\n");
        /* fall through */
    case 2:
        printf("  start sampling\n");
        break;
    default:
        printf("  unknown stage %u: nothing done\n", stage);
        break;
    }
}
```

Called with `stage == 1` this prints the second and third lines. Deliberate fall-through is
rare; a forgotten `break` is a classic bug. Case labels must be integer constant expressions
(literals, `enum` constants, macros), not `const` variables. GCC's `-Wimplicit-fallthrough`
(in `-Wextra`) warns unless a comment such as `/* fall through */` marks the intent; Clang
needs the flag named explicitly and accepts only an attribute, standardised in C23 as
`[[fallthrough]]`. Always write a `default`.

### 6.2 Functions, prototypes and pass-by-value

A *prototype* is a declaration that lists the parameter types; with one in scope the compiler
checks the argument count and converts each argument. Two historical holes still matter:

- In C11, `int f();` is **not** a prototype: empty parentheses mean "parameters unspecified"
  and calls are not checked. Write `int f(void)`. (C23 gives `()` the C++ meaning.)
- C89 allowed calling an undeclared function and assumed it returned `int`. C99 removed the
  rule, but GCC only warned until version 14 and Clang until 16. A missing
  `#include <stdlib.h>` made `malloc` "return `int`" and truncated pointers on 64-bit
  machines. With `-Werror`, every version rejects it.

**Arguments are passed by value.** Each parameter is a new object initialised with a copy of
the argument; assigning to it changes the copy. To let a function modify the caller's object,
pass the object's address, a pointer, itself passed by value:

```c
/* examples/control_flow.c (excerpt) */
static void try_to_clear(int level)
{
    level = 0;
    (void)level; /* tell the compiler the dead store is intentional */
}

static void really_clear(int *level)
{
    *level = 0;
}
```

After `try_to_clear(level)` the caller's `level` is unchanged; after `really_clear(&level)`
it is 0. A `struct` argument is copied whole. Arrays appear to be an exception; chapter 1.02
explains why they are not.

### 6.3 Recursion

Each call creates a *stack frame* holding that call's parameters, locals and return address,
so every active call of a recursive function has its own copies. The cost is stack: depth ×
frame size must fit. A Linux process typically has 8 MiB and a guard page that turns overflow
into a crash. A bare-metal or RTOS task stack is often a few hundred bytes to a few kilobytes
with no guard, so overflow silently overwrites whatever lies beyond it. Firmware coding
standards therefore forbid recursion or demand a proven bound; `examples/control_flow.c`
shows Euclid's algorithm both recursively and as a loop.

## 7. Scope, lifetime and initialization

Three properties must be kept apart:

- **Scope**: where a *name* is visible, at compile time. *File scope* (declared outside any
  function) or *block scope* (inside `{ }`).
- **Storage duration**: when the *object* exists at run time. *Static* (the whole run),
  *automatic* (while its block executes) or *allocated* (`malloc` to `free`).
- **Linkage**: whether the same name in another translation unit means the same object:
  *external*, *internal* or *none*.

| Declaration | Scope | Storage duration | Linkage | Value with no initializer |
|---|---|---|---|---|
| `uint32_t boot_count;` outside functions | file | static | external | zero |
| `static uint32_t error_total;` outside functions | file | static | internal | zero |
| `uint32_t n;` inside a function | block | automatic | none | **indeterminate** |
| `static uint32_t last_id;` inside a function | block | static | none | zero |
| object from `malloc` | (no name) | allocated | none | **indeterminate** |

`static` therefore does two unrelated jobs: at file scope it changes linkage; inside a
function it changes storage duration, so the variable keeps its value between calls.

```mermaid
flowchart TD
    Q1{"Does the declaration<br/>have an initializer?"}
    Q1 -->|"yes, complete"| V["starts with the given value"]
    Q1 -->|"yes, but shorter<br/>than the object"| P["listed parts as written,<br/>every other element or member zero"]
    Q1 -->|no| Q2{"Storage duration?"}
    Q2 -->|"static: file scope<br/>or 'static' local"| Z["zero (null for pointers)"]
    Q2 -->|"automatic: ordinary local"| I["indeterminate: must not be read"]
    Q2 -->|"allocated: malloc"| H["indeterminate<br/>(calloc gives all-zero bytes)"]
```

The rules behind the diagram:

1. A static-duration object without an initializer is zero-initialized, member by member. An
   initializer must be a constant expression and takes effect before `main`. On a hosted
   system the loader arranges that. On a microcontroller *your startup code* does: it copies
   the initial values of `.data` from flash to RAM and zeroes `.bss`. If that code is wrong,
   "zero-initialized" variables are not zero.
2. An automatic object without an initializer holds whatever its stack slot or register last
   contained. Reading it is a bug, usually undefined behaviour; debug builds often appear to
   work because fresh stack memory happens to be zero.
3. A brace initializer that covers part of an array or structure zeroes the rest:
   `int32_t samples[5] = {7, 8};` gives `7 8 0 0 0`, and `= {0}` is the idiom for "all zero".

Real output of [`examples/scope_init.c`](examples/scope_init.c):

```text
static storage without an initializer starts at zero: boot_count = 0
static storage with an initializer: error_total = 100
a static local keeps its value between calls: 1001 1002 1003
an automatic local starts fresh on each call: 3 3
block-scoped loop total = 60
int32_t samples[5] = {7, 8}      -> 7 8 0 0 0
struct config cfg = {.baud = 115200} -> baud=115200 parity=0 stop_bits=0
struct config blank = {0}        -> baud=0 parity=0 stop_bits=0
```

## 8. Formatted I/O: `printf` and `scanf`

`int printf(const char *format, ...)` is *variadic*: the `...` accepts any number of
arguments of any type. The compiler passes them after the *default argument promotions*
(`char` and `short` become `int`, `float` becomes `double`) and passes **no type
information**. At run time `printf` walks the format string and fetches the next argument *as
the type each conversion names*. Nothing checks that they agree. A mismatch is undefined
behaviour, and the mechanism explains the symptoms: `%d` with a 64-bit argument reads half of
it on a 32-bit target; `%d` with a `double` reads an integer register while the value sits in
a floating-point register; `%s` with an integer dereferences it and crashes.

| Conversion | Argument type | Conversion | Argument type |
|---|---|---|---|
| `%d` | `int` | `%zu` | `size_t` |
| `%u`, `%x`, `%X` | `unsigned int` | `%td` | `ptrdiff_t` |
| `%ld`, `%lu` | `long`, `unsigned long` | `%c` | `int` (a character) |
| `%lld`, `%llu` | `long long`, `unsigned long long` | `%s` | `char *` to a zero-terminated string |
| `%f`, `%e`, `%g` | `double` | `%p` | `void *` |

Width, precision and flags go between `%` and the letter: `%5d`, `%-5d` (left-aligned),
`%08X` (zero-padded hex), `%.2f`. `%%` prints a percent sign.

**Which conversion matches `uint32_t`?** It depends on the platform. `uint32_t` is
`unsigned int` on Linux x86-64 but `unsigned long` with `arm-none-eabi-gcc`, which answers
`printf("%u", x)` with
`format '%u' expects argument of type 'unsigned int', but argument 2 has type 'uint32_t' {aka 'long unsigned int'}`.
`uint64_t` is `unsigned long` on Linux and `unsigned long long` on macOS. `<inttypes.h>`
provides macros that expand to the right letters, relying on the concatenation of adjacent
string literals:

```c
/* examples/format_io.c (excerpt) */
printf("uint32_t   PRIu32 : %" PRIu32 "\n", ticks);
printf("uint64_t   PRIu64 : %" PRIu64 "\n", total_bytes);
```

The pattern is `PRI` + conversion letter + width: `PRId16`, `PRIu32`, `PRIX8`, `PRIu64`.

**`scanf` is stricter and more dangerous.** Its conversions *store through pointers*, so the
arguments are addresses (`&x`) and the types must match exactly, with no promotions: `%d`
needs `int *`, `%hd` needs `short *`, `%lf` needs `double *` (although `printf` prints a
`double` with `%f`), and fixed-width types use the `SCN` macros (`SCNu32`). Further:

- The return value is the number of items stored, or `EOF`. Check it every time: after a
  failed conversion the offending characters stay in the input.
- `%s` without a width overruns the buffer on long input. For `char name[8]` write `%7s`.
- A number too large for the target type is undefined behaviour.

Production code reads a line with `fgets` and converts with `strtol`/`strtoul`, checking the
end pointer and `errno`; see `parse_long` in [`examples/format_io.c`](examples/format_io.c).
And never pass data as the format: `printf(user_text)` lets the text's own `%` conversions
read arbitrary memory. Write `printf("%s", user_text)`.

## 9. Compiler flags as engineering policy

Each flag is a decision about what the team accepts.

| Flag | What it commits you to |
|---|---|
| `-std=c11` | ISO C11 exactly. Without it GCC 13 compiles a GNU dialect (`gnu17`), and code that leans on extensions will not build elsewhere. |
| `-Wall` | The warnings with a low false-positive rate (not all of them): format mismatches, misleading precedence, unused variables. |
| `-Wextra` | More: signed/unsigned comparison, unused parameters, and in GCC implicit fall-through. |
| `-Wpedantic` | Every diagnostic the standard requires, including for extensions. |
| `-Werror` | A warning fails the build. A warning that scrolls past is not read; a zero-warning baseline makes each new one visible. |
| `-O0`, `-Og`, `-O2`, `-Os` | No optimisation; optimise without hurting debugging; full speed; smallest code (common for firmware). |
| `-g` | Debug information. It lives in separate sections, does not change the generated code and is not loaded into a microcontroller's flash, so keep it on. |
| `-fsanitize=address,undefined` | Host builds: stop at the first invalid memory access or undefined operation. |

Optimisation never changes the behaviour of a correct program. It routinely changes the
behaviour of one with undefined behaviour, the usual explanation for "works in debug, fails
in release".

Warnings depend on the optimisation level too, because some need the data-flow analysis only
the optimiser performs. `examples/diagnostics/bug_uninit.c` adds to a variable that was never
initialized. GCC 13.3 compiles it at `-O0` without a warning and reports it at `-O2`; Clang
18 reports it at `-O0`. Hence: build with two compilers, at the optimisation level you ship.

### Reading a diagnostic

`make diagnostics` in `examples/` compiles the deliberately wrong files. One real message:

```text
diagnostics/bug_format.c: In function 'report':
diagnostics/bug_format.c:13:19: warning: format '%d' expects argument of type 'int', but argument 2 has type 'uint64_t' {aka 'long unsigned int'} [-Wformat=]
   13 |     printf("sent %d bytes\n", bytes_sent);          /* BUG: %d given a 64-bit unsigned value */
      |                  ~^           ~~~~~~~~~~
      |                   |           |
      |                   int         uint64_t {aka long unsigned int}
      |                  %ld
```

Read it in this order:

1. `file:line:column` locates the problem: line 13, column 19, the `%d`.
2. The severity: `warning`, `error` or `note`. A `note` adds information to the diagnostic
   above it.
3. The message states both sides of the disagreement; `aka` shows the real type behind a
   `typedef`.
4. `[-Wformat=]` names the option that controls the warning: your search key in the manual.
5. The suggestion (`%ld`) is right for this platform only; the portable fix is `PRIu64`.

Fix the first diagnostic first: later ones are often consequences. Linker messages look
different: they start with `ld:` and name object files and symbols, not columns. The
question for those is "which object file should define this symbol, and is it on the link
line?".

## 10. Make: a first Makefile and what `make` decides

Recompiling everything after every edit is slow; deciding by hand what to recompile is
unreliable. `make` automates that one decision. A Makefile is a list of rules:

```make
# examples/battmon/Makefile.v1 (excerpt)
battmon-v1: main.o adc_scale.o
	cc main.o adc_scale.o -o battmon-v1

main.o: main.c adc_scale.h
	cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Og -g -c main.c -o main.o
```

Each rule has a **target** (the file to create), **prerequisites** (the files it is made
from) and a **recipe** (shell commands; each line starts with a tab character, not spaces).
The rules form a graph:

```mermaid
flowchart BT
    MC["main.c"] --> MO["main.o"]
    H["adc_scale.h"] --> MO
    H --> AO["adc_scale.o"]
    AC["adc_scale.c"] --> AO
    MO --> EXE["battmon"]
    AO --> EXE
```

Starting from the goal (the first target, or the one named on the command line), `make`
first brings every prerequisite up to date by the same procedure; then, **if the target does
not exist or any prerequisite has a newer modification time, it runs the recipe**. That is
the whole algorithm. `make` knows nothing about C, only timestamps and the edges you
declared, and the classic Makefile bugs follow directly:

- **A missing edge.** If `adc_scale.h` is not a prerequisite, editing it rebuilds nothing:
  objects compiled against the old header are linked with new ones, with no complaint.
- **Flags are not files.** Changing `-O0` to `-O2` makes no target out of date. Run
  `make clean`, or give each configuration its own output directory.
- **A target that is not a file.** `clean` creates no file called `clean`, so its recipe
  always runs, until a file of that name appears and `make` reports that `clean` is up to
  date. `.PHONY: clean` declares the name a command.

One rule per object does not scale. A **pattern rule** covers them all, with **automatic
variables** standing for the names in the rule being applied:

```make
# examples/battmon/Makefile (excerpt)
$(BUILD)/battmon: $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: %.c adc_scale.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
```

`%` matches any stem, `$@` is the target, `$<` the first prerequisite, `$^` all of them.
`CC`, `CFLAGS` and `LDFLAGS` are conventional names; `CC` is predefined as `cc`, and a
variable given on the command line overrides the Makefile, so `make CC=clang` switches
compiler without an edit. Listing headers by hand stops scaling too; compilers can generate
those prerequisites (`-MMD -MP`, chapter 3.08).

Three options let you question `make` instead of guessing: `make -n` prints the commands
without running them, `make -W file` plans as if `file` had just been edited, and `make -B`
rebuilds everything.

## 11. Coming from C++

C is not "C++ without classes", and it is not a subset of C++. The habits to replace:

| In C++ you write | In C |
|---|---|
| `void f(T& x)` | No references. Pass an address: `void f(T *x)`, call `f(&x)`. |
| overloads, default arguments | One name is one function: `scale_f`, `scale_i`. Symbols are therefore unmangled, which makes C the common ABI. `_Generic` can dispatch on type. |
| classes, constructors, destructors, RAII | A `struct` is plain data. Initialisation and cleanup are functions you call explicitly, on every path. Errors are return values. |
| templates | Macros, `void *` with an explicit size, or one function per type. |
| `new T[n]` / `delete[]` | `p = malloc(n * sizeof *p)` / `free(p)`: no constructor, uninitialised memory, `NULL` on failure. |
| a cast to convert from `void *` | `void *` converts to and from any object pointer type implicitly. Do not cast the result of `malloc`. |
| `struct point { ... }; point p;` | Tags have their own name space: `struct point p;`, or add `typedef struct point point_t;`. |
| `bool`, `true`, `nullptr` | `<stdbool.h>`; `NULL`. |
| `const int N = 8; int a[N];` | A `const` object is not a constant expression: `enum { N = 8 };` or `#define`. |
| `int f()` takes no arguments | `int f(void)`. |
| namespaces | A prefix per module (`adc_`, `tt_`), and `static` for private names. |
| aggregate initialisation | *Designated initializers* in any order, `{.y = 40, .x = 10}`, and *compound literals*, `(point_t){.x = 1, .y = 2}`. |

Also: `'a'` is an `int`; a string literal has type `char[]` although writing to it is
undefined, so point to it with `const char *`. Dynamic allocation is the subject of
[chapter 1.04](../04-dynamic-memory-management/README.md); much firmware avoids the heap
entirely. Mixing the two languages in one program is covered in
[chapter 2.01](../../02-modern-cpp/01-cpp-core-language/README.md).

```c
/* examples/from_cpp.c (excerpt) */
size_t count = 3;
point_t *pts = malloc(count * sizeof *pts);
if (pts == NULL) {
    fprintf(stderr, "out of memory\n");
    return EXIT_FAILURE;
}
```

## Worked example

**Task.** A Li-ion cell feeds a 2:1 resistor divider connected to a 12-bit ADC with a 3.3 V
reference. Convert raw ADC codes to pin voltage, cell voltage and a crude state of charge
using integers only. The program runs on the host so that every stage can be inspected.
Sources: [`examples/battmon/`](examples/battmon/).

**The arithmetic.** A 12-bit converter produces codes $0 \ldots 2^{12}-1 = 4095$. Taking the
top code as the reference voltage,

$$V_{pin} = \frac{counts \cdot V_{ref}}{4095}, \qquad V_{cell} = 2\,V_{pin}.$$

In millivolts everything stays an integer. For $counts = 2482$:
$2482 \times 3300 = 8\,190\,600$ and $8\,190\,600 / 4095 = 2000.15$, so 2000 mV at the pin
and 4000 mV at the cell. Two details decide whether the C is correct:

- *Width.* The largest product is $4095 \times 3300 = 13\,513\,500$: more than $65\,535$, so
  16 bits are not enough, and far below $2^{32}$, so `uint32_t` is.
- *Rounding.* Integer division truncates; adding half the divisor first rounds to nearest:
  $\lfloor (8\,190\,600 + 2047) / 4095 \rfloor = 2000$.

```c
/* examples/battmon/adc_scale.c (excerpt) */
static uint32_t div_round(uint32_t num, uint32_t den)
{
    return (num + den / 2u) / den; /* adding half the divisor turns truncation into rounding */
}

uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv)
{
    if (counts > ADC_FULL_SCALE) {
        counts = ADC_FULL_SCALE;
    }
    adc_conversions++;

    /* 4095 * 3300 = 13 513 500 does not fit in 16 bits, so the product must be computed in
     * 32 bits. vref_mv is already uint32_t, which would widen counts anyway; the cast states
     * the intent and keeps this line correct if vref_mv is ever narrowed to uint16_t. */
    return div_round((uint32_t)counts * vref_mv, ADC_FULL_SCALE);
}
```

The state of charge is a straight line from 3300 mV (0 %) to 4200 mV (100 %):
$(4000 - 3300) \times 100 / 900 = 77$ after truncation. (A real discharge curve is not a
straight line; the subject here is the C.)

**Step 1: build and run**, in `examples/battmon/`:

```console
$ make
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Og -g -c main.c -o build/main.o
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Og -g -c adc_scale.c -o build/adc_scale.o
cc  build/main.o build/adc_scale.o -o build/battmon
$ make run
./build/battmon < samples.txt
battmon: 5000 is not a 12-bit code, skipped
counts  pin_mV  cell_mV  charge
  2048    1650     3300      0%
  2172    1750     3500     22%
  2296    1850     3700     44%
  2482    2000     4000     77%
  2606    2100     4200    100%
5 conversions
```

**Step 2: stop after each stage.** `make stages` runs the pipeline one stage at a time at
`-O0`. Preprocessing:

```console
$ cc -std=c11 -Wall -Wextra -Wpedantic -Werror -E main.c -o build/stages/main.i
$ wc -l main.c build/stages/main.i
   39 main.c
  968 build/stages/main.i
$ grep -n 'adc_counts_to_mv' build/stages/main.i
896:uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv);
924:        uint32_t pin_mv = adc_counts_to_mv((uint16_t)raw, 3300u);
```

Line 896 is the declaration pasted in from the header; in line 924 the macro `VREF_MV` has
already become `3300u`. Compiling to assembly (`cc -S`) turns the call into three
instructions in `main.s`:

```text
	movl	$3300, %esi
	movl	%eax, %edi
	call	adc_counts_to_mv@PLT
```

The arguments go into registers and the call names a symbol, not an address. After assembling
(`cc -c`), the symbol tables are:

```console
$ nm build/stages/main.o
                 U __isoc99_scanf
                 U __stack_chk_fail
                 U adc_conversions
                 U adc_counts_to_mv
                 U battery_percent
                 U fprintf
                 U fwrite
0000000000000000 T main
                 U printf
                 U puts
                 U stderr
$ nm build/stages/adc_scale.o
0000000000000000 B adc_conversions
0000000000000024 T adc_counts_to_mv
000000000000006c T battery_percent
0000000000000000 t div_round
```

`main.o` defines only `main` and needs everything else. `adc_scale.o` defines the three names
from the header, plus `div_round` in lower case: it is `static`. Three entries in `main.o`
were never typed: `puts` and `fwrite` appear because the compiler replaced `printf` and
`fprintf` calls that print a constant string with cheaper functions; `__isoc99_scanf` is the
name the C library's header gives its C99-conforming `scanf`; `__stack_chk_fail` belongs to
a stack check this distribution's GCC inserts by default. The symbol table shows what the
compiler emitted, not what you wrote.

The relocation for the call is visible in the disassembly of the object file (four lines of
the output shown):

```console
$ objdump -d -r build/stages/main.o
  5f:	be e4 0c 00 00       	mov    $0xce4,%esi
  64:	89 c7                	mov    %eax,%edi
  66:	e8 00 00 00 00       	call   6b <main+0x6b>
			67: R_X86_64_PLT32	adc_counts_to_mv-0x4
```

`0xce4` is 3300. The `call` is the byte `e8` followed by a four-byte displacement that is
still zero, and the relocation record says: at offset `0x67`, fill in the distance to
`adc_counts_to_mv`. After linking, the symbols have addresses and the hole is filled:

```console
$ nm build/stages/battmon | grep -E ' (adc_|battery|div_round|main$)'
000000000000402c B adc_conversions
0000000000001345 T adc_counts_to_mv
000000000000138d T battery_percent
0000000000001321 t div_round
00000000000011e9 T main
$ objdump -d build/stages/battmon | grep 'call.*<adc_counts_to_mv>'
    124f:	e8 f1 00 00 00       	call   1345 <adc_counts_to_mv>
```

Check it: the displacement counts from the next instruction, at `0x124f + 5 = 0x1254`, and
`0x1254 + 0xf1 = 0x1345`, the address of `adc_counts_to_mv`. That subtraction is
"relocation". Finally, `size` reports the bytes per section:

```console
$ size build/stages/main.o build/stages/adc_scale.o build/stages/battmon
   text	   data	    bss	    dec	    hex	filename
    552	      0	      0	    552	    228	build/stages/main.o
    334	      0	      4	    338	    152	build/stages/adc_scale.o
   2672	    640	     16	   3328	    d00	build/stages/battmon
```

The 4 bytes of `.bss` in `adc_scale.o` are `adc_conversions`. On a microcontroller `text` and
`data` cost flash; `data` and `bss` cost RAM.

**Step 3: watch `make` decide.**

```console
$ make
make: Nothing to be done for 'all'.
$ touch adc_scale.c
$ make
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Og -g -c adc_scale.c -o build/adc_scale.o
cc  build/main.o build/adc_scale.o -o build/battmon
```

Only the edited file is recompiled, then the program is relinked. `make -n -W adc_scale.h`
shows that editing the header would recompile both sources.

**Step 4: the same source for another machine.** `make arm` compiles `adc_scale.c` for a
Cortex-M4. Only the compiler changes:

```console
$ make arm
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Wall -Wextra -Wpedantic -Werror -Os -c adc_scale.c
   text	   data	    bss	    dec	    hex	filename
     88	      0	      4	     92	     5c	build/arm/adc_scale.o
00000000 B adc_conversions
00000000 T adc_counts_to_mv
00000024 T battery_percent
```

Both functions occupy 88 bytes of flash. `div_round` has vanished: at `-Os` the compiler
inlined it, which it may do because `static` guarantees no other file can call it. This
object is compiled only; a firmware image also needs startup code and a linker script
(chapter 4.02).

## Common mistakes

1. **A definition in a header.** *Symptom:* `multiple definition of 'error_count'` from the
   linker although every file compiles. *Cause:* each translation unit that includes the
   header defines the object; an include guard cannot prevent that. *Fix:*
   `extern int error_count;` in the header, one definition in one `.c` file. *Catch it
   earlier:* the review rule "headers declare, sources define"; `make link-errors` in
   `examples/` reproduces the message.

2. **A header edit that does not rebuild its users.** *Symptom:* corrupted data or a crash
   that disappears after `make clean`. *Cause:* the header is missing from a rule's
   prerequisites, so an object compiled against the old structure layout is linked with new
   ones. *Fix:* list the header, or generate dependencies with `-MMD -MP`. *Catch it
   earlier:* `make -n -W the_header.h` must show every file that includes it.

3. **`%d` for everything.** *Symptom:* correct output on the PC, wrong numbers or a fault on
   the target, or the reverse. *Cause:* the conversion does not match the argument type
   (`uint32_t`, `size_t`, `uint64_t`); the effect of that undefined behaviour depends on the
   platform's type sizes. *Fix:* `PRIu32`, `%zu`, `PRIu64`. *Catch it earlier:* `-Wall
   -Werror` with every target compiler, not only the host's.

4. **Reading an uninitialized local.** *Symptom:* works at `-O0`, fails at `-O2`, or fails
   after an unrelated function call was added. *Cause:* an automatic variable without an
   initializer holds leftover stack or register contents. *Fix:* initialise at the
   declaration. *Catch it earlier:* build at `-O2` with GCC and with Clang; neither alone
   finds every case.

5. **Multiplying two 16-bit values.** *Symptom:* `uint32_t p = a * b;` with `uint16_t a, b`
   is wrong for large inputs, differently on different targets. *Cause:* the operands are
   promoted to `int`, not to the type of `p`. With a 16-bit `int` the product wraps; with a
   32-bit `int`, $65\,535^2$ overflows a *signed* type, which is undefined. *Fix:* widen one
   operand first: `(uint32_t)a * b`. *Catch it earlier:* host unit tests with extreme values
   under `-fsanitize=undefined`.

6. **Unsuffixed floating constants in firmware.** *Symptom:* a control loop runs many times
   slower than expected and the image grows by kilobytes. *Cause:* `3.3` is a `double`; a
   single-precision FPU cannot help, so software floating-point routines are called. *Fix:*
   `3.3f`, or integer units. *Catch it earlier:* `-Wdouble-promotion`, and unexpected
   double-precision helper symbols in the image's `nm` output.

7. **Trusting `scanf`.** *Symptom:* an endless loop on bad input, or memory corruption on
   long input. *Cause:* the return value was not checked, so a failed conversion left the
   same characters to be read again; or `%s` had no width. *Fix:* compare the return value
   with the number of conversions and give `%s` a width, or use `fgets` + `strtol`. *Catch it
   earlier:* test every input routine with empty, non-numeric and over-long input.

## In industry

- **C is the language below applications.** The Linux kernel (GNU C11 since version 5.18),
  the FreeRTOS and Zephyr kernels, vendor HALs and bootloaders are C.
- **Real builds are this pipeline, generated.** CMake with Ninja or Make, Zephyr's `west`,
  ESP-IDF's `idf.py` and the kernel's Kbuild all end in the same compile and link commands.
  When a build misbehaves, engineers make it print them (`make V=1`, `ninja -v`).
- **Warnings-as-errors and two compilers in CI.** Teams gate merges on `-Wall -Wextra
  -Werror` builds with GCC and Clang, run host unit tests under the sanitizers, and add
  static analysis such as `cppcheck` and `clang-tidy`
  ([chapter 1.12](../12-defensive-c-and-coding-standards/README.md)).
- **Coding standards encode this chapter.** MISRA C:2012 asks for fixed-width typedefs
  (Directive 4.6), a `break` ending every switch clause (Rule 16.3) and no recursion (Rule
  17.2); these numbers are quoted from memory and are (unverified) against the text.
- **Size is a tracked metric.** Firmware CI runs `arm-none-eabi-size` against a flash and
  RAM budget, and `nm --size-sort` finds what grew.

## Reading the documentation

**The C standard.** The official text is ISO/IEC 9899:2011; the committee's final public
draft, **N1570**, is free and is what engineers cite. Clause 5 is *Environment*, clause 6
*Language*, clause 7 *Library*. This chapter's facts are in:

| Topic | N1570 section |
|---|---|
| Hosted and freestanding conformance, required headers | 4; 5.1.2.1 and 5.1.2.2 |
| Translation phases | 5.1.1.2 |
| Minimum ranges of the integer types | 5.2.4.2.1 |
| Scope, linkage, storage duration | 6.2.1, 6.2.2, 6.2.4 |
| Integer promotions, usual arithmetic conversions | 6.3.1.1, 6.3.1.8 |
| Type of an integer constant (the table) | 6.4.4.1 |
| `sizeof`, shifts, `&&`, the comma operator | 6.5.3.4, 6.5.7, 6.5.13, 6.5.17 |
| Initialization; `switch` | 6.7.9; 6.8.4.2 |
| External and tentative definitions | 6.9, 6.9.2 |
| `<inttypes.h>`, `<stdint.h>`, `fprintf`, `fscanf` | 7.8, 7.20, 7.21.6.1, 7.21.6.2 |
| All unspecified, undefined and implementation-defined behaviour | Annex J |

Read it with three keywords in mind. "Shall" in a *Constraints* paragraph means the compiler
must diagnose a violation; "shall" elsewhere means a violation is undefined behaviour, no
diagnostic required; "implementation-defined" sends you to the compiler manual. The standard
has no precedence table (precedence follows from the grammar in 6.5); use K&R section 2.12
or cppreference's "C Operator Precedence".

**The compiler manual.** In *Using the GNU Compiler Collection*, "Options Controlling the
Kind of Output" documents `-E`, `-S`, `-c` and `-o`; "Options to Request or Suppress
Warnings" lists exactly what `-Wall` and `-Wextra` enable; "Options That Control
Optimization" defines the `-O` levels; "C Implementation-Defined Behavior" answers each
"implementation-defined" for GCC. Offline: `gcc --help=warnings` and
`gcc -Q --help=optimizers -O2`.

**What does this target do?** Ask the compiler for its predefined macros:
`echo | cc -dM -E - | grep -E 'SIZEOF|CHAR_UNSIGNED|UINT32_TYPE'` (substitute
`arm-none-eabi-gcc` for the Cortex-M answers). The authority is the platform ABI, for
Cortex-M the *Procedure Call Standard for the Arm Architecture*.

**Make and the binary utilities.** In the *GNU Make Manual* read "An Introduction to
Makefiles", "Writing Rules" and, in "Using Implicit Rules", pattern rules and "Automatic
Variables"; `make -p` prints every built-in rule and variable. `nm`, `objdump` and `size`
are in *GNU Binary Utilities* and their `man` pages; library functions are in manual
section 3 (`man 3 printf`).

## Practical lab

In [lab.md](lab.md) you build a small tick-time library and command-line tool from an empty
Makefile: you make a header self-contained and guarded, implement overflow-safe conversions
between milliseconds and timer ticks (including a timeout test that survives counter
wrap-around), write the `scanf`/`printf` front end, and write the Makefile whose incremental
decisions the self-check interrogates with `make -n -W`. The skeleton is in `lab/`; `make
test` there fails until your work is complete. Plan two to three hours.

## Exercises

Twelve exercises, from stage identification and predict-the-output to a build-policy design
task, are in [exercises.md](exercises.md). Worked solutions are kept separately in
`solutions/` (start at `solutions/solutions.md`); attempt each exercise before opening them.

## Knowledge check

[quiz.yaml](quiz.yaml) holds 14 questions: run `eng quiz tb-1-01-c-foundations-and-build-process`.
The spaced-repetition deck is [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers are in [interview.yaml](interview.yaml).

1. What happens between `gcc main.c util.c -o app` and an executable?
2. Declaration versus definition: what belongs in a header?
3. How do you diagnose `undefined reference` and `multiple definition` errors?
4. Why `uint32_t` instead of `int`, and how do you print one portably?
5. What is wrong with `if (status & READY == 0)`? What is `a + b > 255` for
   `uint8_t a = 200, b = 100`?
6. What is the value of a variable you did not initialize?
7. How does `make` decide what to rebuild, and why can a bug vanish after `make clean`?
8. Why is `printf("%d", x)` undefined when `x` is a `double`?
9. Your code works at `-O0` and fails at `-O2`. What do you suspect?
10. You know C++. What changes when you write C?

## Summary

- A build is four stages: preprocess (text), compile (one typed translation unit), assemble
  (an object file with sections, symbols and relocations), link (resolve names, lay out,
  patch addresses). `-E`, `-S`, `-c` stop after the first three; `nm`, `objdump -d -r` and
  `size` show the results.
- The compiler checks types within one translation unit; the linker matches names without
  types. Headers declare, sources define, and each external name has one definition.
- The standard guarantees minimum ranges only: use `<stdint.h>` where width matters, and
  remember that narrow operands are promoted to `int`.
- Parenthesise bitwise and shift operators. Precedence is grouping, not evaluation order.
- Static storage starts at zero; automatic and `malloc` storage is indeterminate; a partial
  initializer zeroes the rest.
- `printf` and `scanf` trust the format string: use `<inttypes.h>` and check what `scanf`
  returns.
- `-std=c11 -Wall -Wextra -Wpedantic -Werror` is policy; build with two compilers at the
  shipping optimisation level.
- `make` rebuilds what is missing or older than a prerequisite, and knows only the edges you
  wrote.

## References

- ISO/IEC 9899:2011, *Programming languages — C* (C11). Public final draft N1570:
  <https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf>; sections as listed above.
- B. W. Kernighan and D. M. Ritchie, *The C Programming Language*, 2nd edition: chapters 1–4,
  section 2.12 "Precedence and Order of Evaluation", Appendix A.
- J. Gustedt, *Modern C*: the same ground with C11/C17 idioms.
- R. E. Bryant and D. R. O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd
  edition: chapter 2 (data representation) and chapter 7 "Linking".
- J. R. Levine, *Linkers and Loaders*.
- *Using the GNU Compiler Collection (GCC)*:
  <https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html>,
  <https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html>,
  <https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html>,
  <https://gcc.gnu.org/onlinedocs/gcc/C-Implementation.html>.
- *Clang Compiler User's Manual* <https://clang.llvm.org/docs/UsersManual.html>.
- *GNU Make Manual* <https://www.gnu.org/software/make/manual/make.html>.
- *GNU Binary Utilities* <https://sourceware.org/binutils/docs/binutils/> (`nm`, `objdump`,
  `size`).
- cppreference: "C Operator Precedence"
  <https://en.cppreference.com/w/c/language/operator_precedence>; "Fixed width integer types"
  <https://en.cppreference.com/w/c/types/integer>; `printf`
  <https://en.cppreference.com/w/c/io/fprintf>.
- Arm, *Procedure Call Standard for the Arm Architecture* (cited by title).
- MISRA, *MISRA C:2012 — Guidelines for the use of the C language in critical systems* (cited
  by title; rule numbers in this chapter are (unverified) against the text).
- Linux kernel documentation, "Programming Language"
  <https://docs.kernel.org/process/programming-language.html>.
