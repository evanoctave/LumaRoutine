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

> **Why this matters** Every firmware image and every systems program you will ever ship comes
> out of the same four-stage pipeline, and a large share of real C bugs trace back to a rule in
> this chapter: a type narrower than you assumed, a declaration that disagrees with its
> definition, a format string that lies about its arguments, an object file that was not
> rebuilt. With the model built here you can look at any compiler or linker message and know
> which stage is speaking, what it knew at that moment, and what to change.

## Learning objectives

After this chapter you can:

- name the four translation stages, stop the compiler after each one (`-E`, `-S`, `-c`) and say
  what each output file contains;
- read `nm`, `objdump -d -r` and `size` output and predict whether a set of object files links;
- split a program into headers and source files so that every external name has exactly one
  definition, and explain what an include guard does and does not prevent;
- choose integer types by required range, state what the standard guarantees about `char`,
  `int` and `long`, and justify `<stdint.h>` types in firmware;
- evaluate expressions that involve precedence traps, short-circuit operators, integer
  division and shifts;
- state the initial value of any object from where and how it was declared;
- write `printf`/`scanf` calls whose conversions match their arguments on every platform;
- justify each flag in `-std=c11 -Wall -Wextra -Wpedantic -Werror` and read a diagnostic;
- write a Makefile with a pattern rule and predict which commands `make` runs after an edit;
- list the C++ habits that do not carry over to C and write the C equivalent.

## Prerequisites and where this leads

You need a shell, a C compiler (`cc`, which is GCC on Linux and Clang on macOS), `make`, and
the programming experience of a data-structures course. No C experience is assumed; C++
experience is assumed and addressed directly in section 11.

This chapter is the base of Part 1. It introduces several topics that later chapters develop:

- pointers and arrays, mentioned here only where unavoidable:
  [1.02 Pointers, arrays and strings](../02-pointers-arrays-strings/README.md);
- where objects live in memory:
  [1.03 The memory model](../03-memory-model-stack-heap-static/README.md);
- integer promotions, conversions and undefined behaviour in full:
  [1.07 Undefined behavior and the integer rules](../07-undefined-behavior-and-integer-rules/README.md);
- macros, `static`, `extern`, `const`, `volatile`:
  [1.08 The preprocessor, linkage and qualifiers](../08-preprocessor-linkage-and-qualifiers/README.md);
- object files, relocation and linker scripts in depth:
  [3.07 Linkers, loaders and object files](../../03-machine-level/07-linkers-loaders-and-object-files/README.md);
- Make beyond a first Makefile, and CMake:
  [3.08 Build systems](../../03-machine-level/08-build-systems-make-and-cmake/README.md);
- what must happen before `main` on a microcontroller:
  [4.02 Bare-metal programming and startup](../../04-embedded-systems/02-bare-metal-programming-and-startup/README.md).

## 1. Why C, and what "a C implementation" is

C is a thin and predictable layer over the machine. An assignment becomes a load and a store,
a function call becomes a branch and a return, a `struct` is its members laid out in order.
There is no hidden runtime: no garbage collector, no exceptions, no memory allocated behind
your back. A C function can run as soon as a stack pointer has been set, which is why the
first code after reset, the bootloader, the interrupt handlers and the kernel are written in
it. The ecosystem follows from that: every microcontroller vendor ships a C compiler and C
header files describing the registers, every operating system exposes its interface as C
functions, and every other language's "foreign function interface" speaks the C calling
convention. When you write firmware for the STM32 or a Linux driver, C is not one option
among several; it is the language the documentation is written in.

The C standard (this repository uses C11, ISO/IEC 9899:2011) does not describe GCC. It
describes an abstract *implementation*: a compiler, a library and the conventions of one
target, taken together. It distinguishes two kinds:

| | Hosted implementation | Freestanding implementation |
|---|---|---|
| Typical target | a program under Linux or macOS | bare-metal firmware, a kernel |
| Program start | `int main(void)` or `int main(int argc, char *argv[])` | implementation-defined; often a reset handler that later calls `main` |
| Library | the complete standard library | only the headers that need no runtime: `<float.h>`, `<iso646.h>`, `<limits.h>`, `<stdalign.h>`, `<stdarg.h>`, `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`, `<stdnoreturn.h>` |
| GCC/Clang switch | default | `-ffreestanding` (sets `__STDC_HOSTED__` to 0) |

In practice an embedded toolchain gives you a freestanding compiler plus a small C library
(newlib or picolibc) that you may link. `printf` then exists, but prints nothing until you
supply the function that sends one character to a UART. Chapter 4.02 builds that from nothing.

The standard also leaves some behaviour open on purpose, and classifies how:

- **implementation-defined**: the implementation chooses and documents it (the size of `int`,
  whether plain `char` is signed);
- **unspecified**: one of several allowed outcomes, no documentation required (the order in
  which function arguments are evaluated);
- **undefined**: the standard imposes no requirement at all (signed overflow, reading outside
  an array). The compiler may assume it never happens.

This chapter flags each category where it first appears; chapter 1.07 treats undefined
behaviour systematically.

## 2. The translation pipeline: from text to executable

`cc main.c adc_scale.c -o battmon` looks like one step. It is four programs run in sequence
by a *driver* (the `cc`, `gcc` or `clang` command itself), and each has a different view of
your code.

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

| Stage | Stop after it with | Input → output | What it knows | Typical errors |
|---|---|---|---|---|
| Preprocess | `cc -E` | `.c` + headers → `.i` | text and macros only, no C types | `No such file or directory`, `#error` |
| Compile | `cc -S` | `.i` → `.s` | one translation unit, fully typed | syntax errors, type errors, nearly all warnings |
| Assemble | `cc -c` | `.s` → `.o` | instructions and symbol names | rare unless you write assembly |
| Link | (no flag) | `.o` files + libraries → executable | names, sections, addresses; no types | `undefined reference`, `multiple definition` |

**Preprocessing** is text substitution. `#include` pastes the named file in place, `#define`
replaces tokens, `#if` keeps or drops lines, comments disappear. The result is one
*translation unit*: a single stream of C with nothing left to look up. In the worked example
the 39 lines of `main.c` become 968 lines. Macro names do not survive: after this stage
`VREF_MV` is simply `3300u`, so neither the compiler's diagnostics nor the debugger knows the
name.

**Compilation** parses the translation unit, checks types, optimises and emits assembly for
the target processor. The compiler sees one translation unit at a time and never looks into
another `.c` file. All it knows about `adc_counts_to_mv` while compiling `main.c` is the
declaration that the header pasted in; that is enough to check the call and emit
`call adc_counts_to_mv`, but the address of the function is unknown.

**Assembling** turns the assembly text into a *relocatable object file* (ELF on Linux and on
embedded targets, Mach-O on macOS). An object file contains:

- **sections**: `.text` (machine code), `.rodata` (constants), `.data` (variables with a
  non-zero initial value), `.bss` (variables that start at zero, which is recorded as a size
  only and occupies no space in the file);
- a **symbol table**: each *symbol* is a name bound to a section and an offset, or marked
  undefined, meaning "this file uses the name and someone else must provide it";
- **relocations**: records that say "at offset X of this section, insert the address of
  symbol Y, computed by rule R", one for every place whose final address was unknown.

**Linking** combines objects and libraries in three steps. *Symbol resolution* matches every
undefined symbol with exactly one definition. *Layout* merges same-named sections and assigns
final addresses. *Relocation* patches each recorded site with those addresses. On a PC the
defaults decide the layout; on a microcontroller you dictate it with a linker script, because
code must land in flash and variables in RAM (chapter 3.07 and 4.02).

`nm` prints a symbol table. One letter gives the kind of each symbol:

| Letter | Meaning | Comes from |
|---|---|---|
| `T` / `t` | defined in `.text` | a function |
| `D` / `d` | defined in `.data` | a variable with a non-zero initializer |
| `B` / `b` | defined in `.bss` | a variable that starts at zero |
| `R` / `r` | defined in read-only data | a `const` object, a table |
| `U` | undefined here | a use of something defined elsewhere |

Upper case means the symbol is global (visible to the linker from other files); lower case
means local to this object file, which is what `static` at file scope produces.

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

Every arrow is one resolution. An undefined symbol with no arrow is an `undefined reference`
error; two definitions competing for one arrow are a `multiple definition` error. The linker
matches **names only**: it has no idea what type either side believed the symbol had.

## 3. Declarations, definitions and headers

A **declaration** tells the compiler that a name exists and what its type is. A
**definition** is a declaration that also creates the thing: storage for an object, a body
for a function.

| Code at file scope | Kind |
|---|---|
| `extern uint32_t adc_conversions;` | declaration of an object |
| `uint32_t adc_conversions;` | definition (reserves 4 bytes) |
| `uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv);` | declaration (a *prototype*) |
| `uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv) { ... }` | definition |
| `struct point { int32_t x; int32_t y; };` | defines a *type*; creates no object |

C's one-definition rule is short: in the whole program, each object or function with external
linkage that is used must have **exactly one** definition, and may have any number of
declarations that agree with it. Neither tool can enforce all of this. The compiler sees one
translation unit, and the linker compares names without types. If `main.c` declares
`int scale(int)` and `scale.c` defines `long scale(long)`, both files compile, the program
links, and the behaviour is undefined.

Headers exist to close that gap. The convention:

- `adc_scale.h` holds the declarations: the *interface*.
- `adc_scale.c` includes `adc_scale.h` and holds the definitions. Including its own header is
  what lets the compiler compare each declaration with its definition.
- Every user includes `adc_scale.h` and nothing else from the module.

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
reaches this header twice (directly and through another header), the second copy is skipped,
so a type is never defined twice *in one translation unit*. A guard does nothing across
translation units: every `.c` file that includes the header gets its own copy, which is the
intent for declarations and the reason a *definition* in a header fails. Put `int count = 0;`
in a header included by two source files and each object file defines `count`; the guard
cannot help, and the linker reports `multiple definition`. A header may contain declarations,
type definitions, macros and `static inline` functions. It must not contain object
definitions or ordinary function definitions.

Two further points for now. `static` at file scope gives a name *internal linkage*: it is
private to its translation unit, shows up in `nm` in lower case, and cannot clash with
another file's name (chapter 1.08). And a file-scope `int x;` with no initializer is a
*tentative definition*; compilers used to merge duplicates of those across files silently.
GCC 10 and Clang 11 stopped doing so by default (`-fno-common`), which is why old projects
often fail to link after a compiler upgrade.

## 4. Types: what the standard guarantees

### 4.1 Integer types

The standard fixes minimum ranges, not sizes. An $N$-bit signed type is guaranteed to hold at
least $-(2^{N-1}-1) \ldots 2^{N-1}-1$, and an unsigned one $0 \ldots 2^N-1$.

| Type | Guaranteed minimum range | Cortex-M (ILP32) | Linux/macOS 64-bit (LP64) | Arduino Uno (AVR) |
|---|---|---|---|---|
| `char` | 8 bits | 8 | 8 | 8 |
| `short` | $\pm 32\,767$ (16 bits) | 16 | 16 | 16 |
| `int` | $\pm 32\,767$ (16 bits) | 32 | 32 | **16** |
| `long` | $\pm 2\,147\,483\,647$ (32 bits) | **32** | **64** | 32 |
| `long long` | $\pm (2^{63}-1)$ (64 bits) | 64 | 64 | 64 |
| pointer | (not an integer type) | 32 | 64 | 16 |

The unsigned minimums follow the same widths: `unsigned int` reaches at least $65\,535$,
`unsigned long` at least $4\,294\,967\,295$. Two consequences. First, `int ms = 40000;` is
correct on your laptop and overflows on the Uno. Second, `long` changes size between the
STM32 and the Linux host you test on. (The guaranteed minimum is $2^{N-1}-1$ in magnitude
rather than $2^{N-1}$ because C11 still permits non-two's-complement machines; every
implementation you will meet is two's complement, and C23 requires it.)

### 4.2 Fixed-width types from `<stdint.h>`

`<stdint.h>` names types by what you need from them:

- `int8_t`, `uint8_t`, `int16_t`, `uint16_t`, `int32_t`, `uint32_t`, `int64_t`, `uint64_t`:
  exactly that many bits, two's complement, no padding;
- `int_least16_t`, `int_fast16_t` and friends: at least that wide (smallest, or fastest);
- `uintptr_t`: an unsigned integer that can hold a pointer;
- limit macros: `UINT32_MAX`, `INT16_MIN`, and so on.

Firmware uses the exact-width types because the things it describes have exact widths: a
32-bit peripheral register, a 16-bit field in a packet, a buffer whose RAM cost must be
known. The same source then means the same thing on an 8-bit AVR, a 32-bit Cortex-M and the
64-bit host that runs your unit tests. Plain `int` remains reasonable for a small loop
counter or a status code, where "at least 16 bits and convenient" is the real requirement.

One trap must be named now and explained in chapter 1.07: operands narrower than `int` are
*promoted* to `int` before arithmetic. With `uint8_t a = 200, b = 100;` the expression
`a + b` is the `int` 300, not 44. The wrap happens only if you store the result back into a
`uint8_t`.

### 4.3 `char`, `bool`, `size_t`

`char`, `signed char` and `unsigned char` are three distinct types. Whether plain `char` is
signed is implementation-defined: it is signed on x86 and on Apple's arm64 platforms, and
unsigned in the Arm EABI used by Cortex-M toolchains and by Linux on Arm. Use `char` for
text only, `uint8_t` for bytes, and never depend on a plain `char` holding a negative value
or one above 127. A character constant such as `'A'` has type `int` in C.

`bool` comes from `<stdbool.h>` (the underlying type is `_Bool`). Converting to `bool` asks
one question, "is it non-zero?", so `(bool)0x100` is 1 while `(uint8_t)0x100` is 0.
Comparison and logical operators produce an `int` that is 0 or 1.

`size_t` is the unsigned type that `sizeof` yields, wide enough for the size of any object;
use it for sizes, counts and array indices and print it with `%zu`. `ptrdiff_t` is the signed
type of a pointer difference (`%td`). Because `size_t` is unsigned, `i >= 0` is always true
for a `size_t i`: a countdown loop written that way never ends.

### 4.4 Floating point

`float` is IEEE-754 single precision on every platform you will use (about 6 reliable decimal
digits) and `double` is double precision (15). Values are binary fractions, so 0.1 has no
exact representation and `0.1 + 0.2 == 0.3` is false; compare with a tolerance. Above
$2^{24} = 16\,777\,216$ a `float` cannot represent every integer.

The firmware point: the Cortex-M4F has a single-precision FPU only. A floating constant
without a suffix is a `double`, so `v * 3.3` converts `v` to `double` and calls software
routines that are far slower and add kilobytes of code, where `v * 3.3f` is one hardware
instruction. Write the `f`, and enable `-Wdouble-promotion` in firmware builds. Very often
integers in a smaller unit (millivolts instead of volts) are the better design; the worked
example uses that.

### 4.5 Literals and suffixes

The type of a constant is decided by its value, base and suffix:

| Literal | Type | Note |
|---|---|---|
| `42` | `int` | decimal without suffix: first of `int`, `long`, `long long` that fits |
| `2147483648` | `long` on LP64, `long long` on ILP32 | too big for a 32-bit `int` |
| `0x80000000` | `unsigned int` | hex and octal may also become unsigned |
| `42u`, `42UL`, `42ULL` | unsigned variants | `u` and `l`/`ll` combine |
| `010` | `int`, value 8 | a leading zero means octal |
| `3.3`, `1e3` | `double` | |
| `3.3f` | `float` | |
| `'A'` | `int` | |

Put `u` on constants that take part in unsigned arithmetic or shifts: `1u << 31` is well
defined, `1 << 31` overflows a 32-bit `int` and is undefined behaviour. For a constant of a
specific width use the `<stdint.h>` macros, for example `UINT64_C(86400000)`. The program
[`examples/types_tour.c`](examples/types_tour.c) prints sizes, ranges and literal types for
the machine it runs on.

## 5. Operators and expressions

Precedence decides how an expression is *grouped*. From tightest to loosest:

| Level | Operators |
|---|---|
| 1 | postfix `()` `[]` `.` `->` `++` `--` |
| 2 | unary `!` `~` `++` `--` `+` `-` `*` `&` `sizeof` `(type)` |
| 3 | `*` `/` `%` |
| 4 | `+` `-` |
| 5 | `<<` `>>` |
| 6 | `<` `<=` `>` `>=` |
| 7 | `==` `!=` |
| 8, 9, 10 | `&` then `^` then <code>&#124;</code> |
| 11, 12 | `&&` then <code>&#124;&#124;</code> |
| 13 | `?:` |
| 14 | `=` `+=` `-=` and the other assignments |
| 15 | `,` |

Two rows cause most of the damage in firmware:

- **Bitwise operators bind looser than comparisons.** `status & MASK == 0` means
  `status & (MASK == 0)`. With a non-zero mask that is `status & 0`, always false.
- **Shifts bind looser than `+` and `-`.** `1u << n + 1` means `1u << (n + 1)`.

The rule that removes the problem: parenthesise every bitwise or shift subexpression that is
mixed with any other operator. `-Wparentheses` (part of `-Wall`) reports both traps.

**Precedence is not order of evaluation.** Grouping says which operands belong to which
operator; it does not say which operand is computed first. Only four operators guarantee
left-to-right evaluation: `&&`, `||`, `?:` and the comma operator. For everything else,
including the arguments of a function call, the order is unspecified.
[`examples/eval_order.c`](examples/eval_order.c) calls a counter function three times inside
one `printf`:

```text
gcc 13.3:   three calls as arguments of one printf: 3 2 1
clang 18.1: three calls as arguments of one printf: 1 2 3
```

Both are correct. Worse, modifying one object twice in an expression without such an
operator in between (`i = i++ + 1`) is undefined behaviour. Keep side effects in separate
statements.

**Short-circuit evaluation.** `a && b` evaluates `b` only if `a` is non-zero; `a || b`
evaluates `b` only if `a` is zero. That makes guards safe: in `den != 0 && num / den > 2` the
division cannot run with a zero divisor. `&` and `|` are different operators: they evaluate
both operands and work bit by bit, so `1 & 2` is 0 while `1 && 2` is 1.

**The comma operator** evaluates its left operand, discards the value, then evaluates the
right operand, whose value is the result. Its legitimate home is the `for` header:
`for (lo = 0, hi = 9; lo < hi; lo++, hi--)`. The commas that separate function arguments or
declarators are punctuation, not this operator.

**`sizeof`** is an operator evaluated by the compiler, not a function. `sizeof expr` or
`sizeof(type)` yields a `size_t`, and the operand is not evaluated, so `sizeof(f())` never
calls `f`. The idiom `sizeof *p` ("the size of whatever `p` points to") stays correct when
the type of `p` changes.

**Division and shifts.** Integer division truncates toward zero (`-7 / 2` is `-3`) and the
remainder takes the sign of the dividend (`-7 % 2` is `-1`); dividing by zero is undefined.
Shifting by a negative count or by at least the width of the promoted left operand is
undefined, as is left-shifting a negative value; right-shifting a negative value is
implementation-defined. Do bit manipulation on unsigned types
([chapter 1.06](../06-bit-manipulation/README.md)). Finally, when a signed and an unsigned
operand of the same width meet, the signed one is converted to unsigned: `-1 < 1u` is false.
`-Wsign-compare` (part of `-Wextra`) reports it. All of these are demonstrated in
[`examples/operators.c`](examples/operators.c).

## 6. Control flow and functions

`if`, `while`, `do … while` and `for` work as in C++. A condition is any scalar value
compared against zero; there is no requirement that it be a `bool`.

### 6.1 `switch` and fall-through

`switch (x)` jumps to the `case` label whose constant equals `x`, and then executes straight
down. A `case` label is only an entry point: it does not end the code above it. Execution
leaves the `switch` at a `break` (or `return`), never at the next label.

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
rare; accidental fall-through (a forgotten `break`) is a classic bug. Case labels must be
integer constant expressions (literals, `enum` constants, macros), not `const` variables.
GCC's `-Wimplicit-fallthrough` (part of `-Wextra`) warns unless a comment such as
`/* fall through */` marks the intent; Clang needs the flag named explicitly and accepts only
an attribute, standardised in C23 as `[[fallthrough]]`. Always write a `default`.

### 6.2 Functions, prototypes and pass-by-value

A *prototype* is a declaration that lists the parameter types. With a prototype in scope the
compiler checks the number of arguments and converts each one to the parameter type. Two
historical holes matter because you will meet them in real code:

- In C11, `int f();` is **not** a prototype. Empty parentheses mean "parameters unspecified",
  and calls are not checked. Write `int f(void)` for a function that takes nothing. (C23
  finally gives `()` the C++ meaning.)
- C89 allowed calling a function that had not been declared at all and assumed it returned
  `int`. C99 removed the rule, but GCC only warned until version 14, and Clang until 16. A
  missing `#include <stdlib.h>` on such a compiler made `malloc` "return `int`" and silently
  truncated pointers on 64-bit machines. With `-Werror`, every compiler version rejects it.

**Arguments are passed by value.** Each parameter is a new object initialised with a copy of
the argument. Assigning to a parameter changes the copy and nothing else. To let a function
modify the caller's object you pass the object's address, a pointer, which is itself passed
by value:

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
it is 0.

A `struct` argument is copied whole, which is correct but costs time and stack for large
structures. An array argument appears to be the exception; chapter 1.02 explains why it is
not.

### 6.3 Recursion

Each call creates a *stack frame* holding that call's parameters, locals and return address.
A recursive function works because every active call has its own frame. The cost is stack
depth: depth × frame size must fit. A Linux process typically gets 8 MiB of stack and a
guard page that turns overflow into a crash. A bare-metal main stack or an RTOS task stack
is often a few hundred bytes to a few kilobytes with no guard at all, so overflow silently
overwrites whatever lies below it. That is why firmware coding standards forbid recursion or
demand a proven bound, and why you should be able to rewrite any recursion as a loop;
`examples/control_flow.c` shows both forms of Euclid's algorithm.

## 7. Scope, lifetime and initialization

Three properties are easily blurred and must be kept apart:

- **Scope** is where a *name* is visible, a compile-time matter: *file scope* (declared
  outside any function, visible to the end of the translation unit) or *block scope*
  (declared inside `{ }`, visible to the closing brace).
- **Storage duration** is when the *object* exists at run time: *static* (the whole run),
  *automatic* (from entry to its block until the block ends), or *allocated* (from `malloc`
  to `free`).
- **Linkage** is whether the same name in another translation unit means the same object:
  *external*, *internal* or *none*.

| Declaration | Scope | Storage duration | Linkage | Value with no initializer |
|---|---|---|---|---|
| `uint32_t boot_count;` outside functions | file | static | external | zero |
| `static uint32_t error_total;` outside functions | file | static | internal | zero |
| `uint32_t n;` inside a function | block | automatic | none | **indeterminate** |
| `static uint32_t last_id;` inside a function | block | static | none | zero |
| object obtained from `malloc` | (no name) | allocated | none | **indeterminate** |

The word `static` therefore does two unrelated jobs. At file scope it changes linkage. Inside
a function it changes storage duration: the variable keeps its value between calls, while
its name stays private to the function.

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

1. An object with static storage duration and no initializer is zero-initialized, member by
   member. Its initializer, if present, must be a constant expression, and takes effect
   before `main` starts. On a hosted system the program loader arranges this. On a
   microcontroller *your startup code* does: it copies the initial values of `.data` from
   flash to RAM and writes zeros over `.bss`. If that code is wrong, "zero-initialized"
   variables are not zero.
2. An automatic object with no initializer holds whatever its stack slot or register last
   contained. Reading it is a bug, and usually undefined behaviour. Debug builds often appear
   to work because fresh stack memory happens to be zero.
3. A brace-enclosed initializer that covers only part of an array or structure
   zero-initializes the rest: `int32_t samples[5] = {7, 8};` gives `7 8 0 0 0`, and `= {0}`
   is the standard idiom for "all zero".
4. An automatic object's initializer is evaluated every time execution reaches the
   declaration.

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

`int printf(const char *format, ...)` is a *variadic* function: the `...` accepts any number
of arguments of any type. The compiler passes them after the *default argument promotions*
(`char` and `short` become `int`, `float` becomes `double`) and passes **no type
information**. At run time `printf` walks the format string and, for each conversion,
fetches the next argument *as the type the conversion names*. Nothing checks that the two
agree. A mismatch is undefined behaviour, and the mechanism explains the symptoms: `%d` with
a 64-bit argument reads half of it on a 32-bit target; `%d` with a `double` reads an integer
register while the value sits in a floating-point register; `%s` with an integer dereferences
it as an address and crashes.

| Conversion | Argument type | Conversion | Argument type |
|---|---|---|---|
| `%d` | `int` | `%zu` | `size_t` |
| `%u`, `%x`, `%X` | `unsigned int` | `%td` | `ptrdiff_t` |
| `%ld`, `%lu` | `long`, `unsigned long` | `%c` | `int` (a character) |
| `%lld`, `%llu` | `long long`, `unsigned long long` | `%s` | `char *` to a zero-terminated string |
| `%f`, `%e`, `%g` | `double` | `%p` | `void *` |

Width, precision and flags go between `%` and the letter: `%5d` (minimum width 5), `%-5d`
(left-aligned), `%08X` (zero-padded hex), `%.2f` (two decimals). `%%` prints a percent sign.

**Which conversion matches `uint32_t`?** It depends on the platform, which is the whole
problem. `uint32_t` is `unsigned int` on Linux x86-64 but `unsigned long` with
`arm-none-eabi-gcc`, where `printf("%u", x)` produces
`format '%u' expects argument of type 'unsigned int', but argument 2 has type 'uint32_t' {aka 'long unsigned int'}`.
`uint64_t` is `unsigned long` on Linux and `unsigned long long` on macOS. `<inttypes.h>`
solves this with macros that expand to the right letters for the current platform, relying
on the fact that adjacent string literals are concatenated:

```c
/* examples/format_io.c (excerpt) */
printf("uint32_t   PRIu32 : %" PRIu32 "\n", ticks);
printf("uint64_t   PRIu64 : %" PRIu64 "\n", total_bytes);
```

The pattern is `PRI` + conversion letter (`d`, `u`, `x`, `X`) + width: `PRId16`, `PRIu32`,
`PRIX8`, `PRIu64`. On the Linux host the program reports that `PRIu32` expands to `"u"` and
`PRIu64` to `"lu"`.

**`scanf` is stricter and more dangerous.** Its conversions *store through pointers*, so the
arguments are addresses (`&x`), and because there are no promotions for pointers the types
must match exactly: `%d` needs `int *`, `%hd` needs `short *`, `%lf` needs `double *`
(although `printf` prints a `double` with `%f`), and fixed-width types use the `SCN` macros
(`SCNu32`). Further rules:

- The return value is the number of items stored, or `EOF`. Check it every time; after a
  failed conversion the offending characters stay in the input and the variables are
  unchanged.
- `%s` without a width writes past the end of the buffer on long input. For `char name[8]`
  write `%7s`.
- A number too large for the target type is undefined behaviour.

Production code therefore reads a line with `fgets` and converts with `strtol`/`strtoul`,
checking the end pointer and `errno`; `parse_long` in
[`examples/format_io.c`](examples/format_io.c) shows the pattern. Finally, never pass data as
the format: `printf(user_text)` lets the text's own `%` conversions read arbitrary memory.
Write `printf("%s", user_text)`.

## 9. Compiler flags as engineering policy

Flags are not decoration; each one is a decision about what the team accepts.

| Flag | What it commits you to |
|---|---|
| `-std=c11` | ISO C11 exactly. Without it GCC 13 compiles a GNU dialect (`gnu17`), and code that silently uses extensions will not build elsewhere. |
| `-Wall` | The warnings with a low false-positive rate (not, despite the name, all of them): format mismatches, misleading precedence, unused variables, missing returns. |
| `-Wextra` | More: signed/unsigned comparison, unused parameters, and in GCC implicit fall-through. |
| `-Wpedantic` | Every diagnostic the standard requires, including for extensions. |
| `-Werror` | A warning fails the build. A warning that scrolls past is not read; a zero-warning baseline makes every new one visible. |
| `-O0`, `-Og`, `-O2`, `-Os` | No optimisation; optimise without hurting debugging; full speed; smallest code (common for firmware). |
| `-g` | Emit debug information. It lives in separate sections, does not change the generated code and is not loaded into a microcontroller's flash, so keep it on. |
| `-fsanitize=address,undefined` | Host builds only: instrument the program to stop at the first invalid memory access or undefined operation. |

Optimisation never changes the behaviour of a correct program. It routinely changes the
behaviour of a program that has undefined behaviour, which is the usual explanation for
"works in the debug build, fails in release".

Warnings also depend on the optimisation level, because some need the data-flow analysis that
only the optimiser performs. `examples/diagnostics/bug_uninit.c` adds to a variable that was
never initialized. GCC 13.3 compiles it at `-O0` with no warning and reports it at `-O2`;
Clang 18 reports it at `-O0`. The policy that follows: build with two compilers, and build
at the optimisation level you ship.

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
2. The severity: `warning`, `error`, or `note`. A `note` never stands alone; it adds
   information to the diagnostic above it.
3. The message, which states both sides of the disagreement, and `aka` ("also known as"),
   which shows the real type behind a `typedef`.
4. `[-Wformat=]` names the option that controls the warning. It is your search key in the
   compiler manual.
5. The suggestion (`%ld`) is correct for this platform only; the portable fix is `PRIu64`.

Fix the first diagnostic first: later ones are often consequences of it. When a message
begins with `In file included from`, the error is in a header and the chain shows how the
compiler reached it. Linker messages look different: they start with `ld:` and name object
files and symbols, not columns. No edit at a source line fixes those; the question to ask is
"which object file should define this symbol, and is it on the link line?".

## 10. Make: a first Makefile and what `make` decides

Recompiling every file after every edit is slow, and deciding by hand what to recompile is
unreliable. `make` automates one decision: *which output files are out of date*. A Makefile
is a list of rules:

```make
# examples/battmon/Makefile.v1 (excerpt)
battmon-v1: main.o adc_scale.o
	cc main.o adc_scale.o -o battmon-v1

main.o: main.c adc_scale.h
	cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Og -g -c main.c -o main.o
```

Each rule has a **target** (the file to create), **prerequisites** (the files it is made
from) and a **recipe** (shell commands, each line starting with a tab character, not
spaces). The rules form a graph:

```mermaid
flowchart BT
    MC["main.c"] --> MO["main.o"]
    H["adc_scale.h"] --> MO
    H --> AO["adc_scale.o"]
    AC["adc_scale.c"] --> AO
    MO --> EXE["battmon"]
    AO --> EXE
```

Starting from the goal (the first target in the file, or the one named on the command line),
`make` does the following for each target: first bring every prerequisite up to date by the
same procedure; then, **if the target does not exist or any prerequisite has a newer
modification time than the target, run the recipe**. That is the entire algorithm. `make`
knows nothing about C. It knows file timestamps and the edges you declared, and every
classic Makefile bug is a consequence:

- **A missing edge.** If `adc_scale.h` is not listed as a prerequisite, editing it rebuilds
  nothing. Objects compiled against the old header are linked with new ones, and two files
  now disagree about a structure layout with no error from any tool.
- **Flags are not files.** Changing `-O0` to `-O2` in the Makefile makes no target out of
  date. Either run `make clean` or give each configuration its own output directory.
- **A target that is not a file.** `clean` creates no file called `clean`, so its recipe
  always runs, unless a file with that name appears, at which point `make` reports that
  `clean` is up to date. Declaring `.PHONY: clean` tells `make` the name is a command.

Writing one rule per object does not scale. A **pattern rule** describes all of them, with
**automatic variables** standing for the names in the rule being applied:

```make
# examples/battmon/Makefile (excerpt)
$(BUILD)/battmon: $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: %.c adc_scale.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
```

`%` matches any stem, `$@` is the target, `$<` the first prerequisite and `$^` all of them.
`CC`, `CFLAGS` and `LDFLAGS` are conventional variable names; `CC` is predefined as `cc`,
and a variable given on the command line overrides the Makefile, so `make CC=clang` switches
compiler without an edit. Listing every header by hand stops scaling too; compilers can
generate the header prerequisites themselves (`-MMD -MP`), which chapter 3.08 covers.

Three options let you question `make` instead of guessing: `make -n` prints the commands
without running them, `make -W file` plans as if `file` had just been edited, and `make -B`
rebuilds everything regardless of timestamps.

## 11. Coming from C++

C is not "C++ without classes", and it is not a subset of C++. The habits to replace:

| In C++ you write | In C |
|---|---|
| `void f(T& x)` | No references. Pass an address: `void f(T *x)`, call `f(&x)`, and decide who checks for `NULL`. |
| overloaded `scale(double)`, `scale(int)`; default arguments | One name is one function. Encode the type in the name (`scale_f`, `scale_i`). Symbol names are therefore unmangled, which is what makes C the common ABI. `_Generic` can dispatch on type at compile time. |
| classes, constructors, destructors, RAII | A `struct` is plain data. Initialisation and cleanup are ordinary functions you call explicitly, on every path. Errors are return values; there are no exceptions. |
| templates | Macros, `void *` with an explicit size, or one function per type. |
| `new T[n]` / `delete[]` | `p = malloc(n * sizeof *p)` / `free(p)`. No constructor runs, the memory is uninitialised, failure returns `NULL`. |
| `T *p = static_cast<T *>(q)` from `void *` | `void *` converts to and from any object pointer type implicitly. Do not cast the result of `malloc`. |
| `struct point { ... }; point p;` | Tags live in a separate name space: `struct point p;`, or add `typedef struct point point_t;`. |
| `bool`, `true`, `nullptr` | `#include <stdbool.h>`; `NULL`. |
| `const int N = 8; int a[N];` | A `const` object is not a constant expression. Use `enum { N = 8 };` or `#define`. |
| `int f()` takes no arguments | Write `int f(void)`. |
| namespaces | A prefix per module (`adc_`, `tt_`) and `static` for private names. |
| aggregate initialisation | *Designated initializers* in any order, `{.y = 40, .x = 10}`, array designators `[3] = 1`, and *compound literals* `(point_t){.x = 1, .y = 2}`. |

Further differences you will trip over once: `'a'` is an `int`; a string literal has type
`char[]` although writing to it is undefined, so point to it with `const char *`; a
file-scope `const` object has external linkage in C. A header meant for both languages wraps
its declarations in `extern "C"` when compiled as C++
([chapter 2.01](../../02-modern-cpp/01-cpp-core-language/README.md)). Dynamic allocation is
covered in [chapter 1.04](../04-dynamic-memory-management/README.md); much firmware avoids
the heap entirely.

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

**Task.** A single Li-ion cell feeds a 2:1 resistor divider connected to a 12-bit ADC with a
3.3 V reference. Convert raw ADC codes to the pin voltage, the cell voltage and a crude
state of charge, using integers only. The program runs on the host so that every build stage
can be inspected; the scaling code is exactly what would run on a microcontroller. Sources:
[`examples/battmon/`](examples/battmon/).

**The arithmetic.** A 12-bit converter produces codes $0 \ldots 2^{12}-1 = 4095$. Taking the
top code as the reference voltage,

$$V_{pin} = \frac{counts \cdot V_{ref}}{4095}, \qquad V_{cell} = 2\,V_{pin}.$$

Working in millivolts keeps everything in integers. For $counts = 2482$:
$2482 \times 3300 = 8\,190\,600$, and $8\,190\,600 / 4095 = 2000.15$, so 2000 mV at the pin
and 4000 mV at the cell. Two details decide whether the C is correct:

- *Width.* The largest product is $4095 \times 3300 = 13\,513\,500$. That exceeds
  $65\,535$, so it does not fit in 16 bits, and is far below $2^{32}$, so `uint32_t` is
  enough. The multiplication must be carried out in 32 bits.
- *Rounding.* Integer division truncates. Adding half the divisor first rounds to nearest:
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
$(4000 - 3300) \times 100 / 900 = 77$ after truncation. A real discharge curve is not a
straight line; the point here is the C.

**Step 1: build and run.** In `examples/battmon/`:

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
`-O0` and inspects the results. Preprocessing:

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
already become `3300u`. Compiling to assembly (`cc -S`) turns that call into three
instructions in `main.s`:

```text
	movl	$3300, %esi
	movl	%eax, %edi
	call	adc_counts_to_mv@PLT
```

The arguments go into registers and the call names a symbol, not an address. After
assembling (`cc -c`), the symbol tables are:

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

`main.o` defines only `main` and needs everything else. `adc_scale.o` defines the three
names from the header, plus `div_round` in lower case: it is `static`, so the linker will
not offer it to other files. Three entries in `main.o` were never written in the source, and
each shows a real mechanism: `puts` and `fwrite` appear because the compiler replaced
`printf` and `fprintf` calls that print a constant string with cheaper functions;
`__isoc99_scanf` is the name the C library's header gives the C99-conforming `scanf`; and
`__stack_chk_fail` belongs to the stack-overflow check that this distribution's GCC inserts
by default. The symbol table shows what the compiler emitted, not what you typed.

The relocation for the call is visible in the disassembly of the object file (four lines
of the output shown):

```console
$ objdump -d -r build/stages/main.o
  5f:	be e4 0c 00 00       	mov    $0xce4,%esi
  64:	89 c7                	mov    %eax,%edi
  66:	e8 00 00 00 00       	call   6b <main+0x6b>
			67: R_X86_64_PLT32	adc_counts_to_mv-0x4
```

`0xce4` is 3300. The `call` instruction is the byte `e8` followed by a four-byte
displacement that is still zero, and the relocation record says: at offset `0x67`, fill in
the distance to `adc_counts_to_mv`. After linking, the symbols have addresses and the hole is
filled:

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

Check it: the displacement is relative to the next instruction, at `0x124f + 5 = 0x1254`,
and `0x1254 + 0xf1 = 0x1345`, the address of `adc_counts_to_mv`. That subtraction is
"relocation". Finally `size` reports how many bytes each section takes:

```console
$ size build/stages/main.o build/stages/adc_scale.o build/stages/battmon
   text	   data	    bss	    dec	    hex	filename
    552	      0	      0	    552	    228	build/stages/main.o
    334	      0	      4	    338	    152	build/stages/adc_scale.o
   2672	    640	     16	   3328	    d00	build/stages/battmon
```

The 4 bytes of `.bss` in `adc_scale.o` are `adc_conversions`. On a microcontroller `text`
and `data` cost flash, and `data` and `bss` cost RAM.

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
shows that an edit to the header would recompile both sources.

**Step 4: the same source for another machine.** `make arm` compiles `adc_scale.c` for a
Cortex-M4. Nothing changes but the compiler:

```console
$ make arm
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Wall -Wextra -Wpedantic -Werror -Os -c adc_scale.c
   text	   data	    bss	    dec	    hex	filename
     88	      0	      4	     92	     5c	build/arm/adc_scale.o
00000000 B adc_conversions
00000000 T adc_counts_to_mv
00000024 T battery_percent
```

The two conversion functions occupy 88 bytes of flash. `div_round` has vanished from the
symbol table: at `-Os` the compiler inlined it, which it may do precisely because `static`
guarantees that no other file can call it. This object file is compiled only; turning it into
a running firmware image needs startup code and a linker script (chapter 4.02).

## Common mistakes

1. **A definition in a header.**
   *Symptom:* `multiple definition of 'error_count'` from the linker, although every file
   compiles. *Cause:* each translation unit that includes the header defines the object; an
   include guard cannot prevent that. *Fix:* `extern int error_count;` in the header, one
   `int error_count;` in one `.c` file. *Catch it earlier:* review rule "headers declare,
   sources define"; `make link-errors` in `examples/` reproduces the message.

2. **A header edit that does not rebuild its users.**
   *Symptom:* corrupted data or a crash that disappears after `make clean`. *Cause:* a header
   is missing from a rule's prerequisites, so an object compiled against the old structure
   layout is linked with new ones. *Fix:* list the header, or generate dependencies with
   `-MMD -MP`. *Catch it earlier:* `make -n -W the_header.h` must show every file that
   includes it.

3. **`%d` for everything.**
   *Symptom:* correct output on the PC, wrong numbers or a fault on the target, or the
   reverse. *Cause:* the conversion does not match the argument type (`uint32_t`, `size_t`,
   `uint64_t`), which is undefined behaviour whose effect depends on the platform's type
   sizes. *Fix:* `PRIu32`, `%zu`, `PRIu64`. *Catch it earlier:* `-Wall -Werror` on every
   target compiler, not only the host's.

4. **`if (status & MASK == 0)`.**
   *Symptom:* a branch that is never (or always) taken. *Cause:* `==` binds tighter than `&`.
   *Fix:* `if ((status & MASK) == 0)`. *Catch it earlier:* `-Wparentheses`, and the habit of
   parenthesising every bitwise subexpression.

5. **Reading an uninitialized local.**
   *Symptom:* works at `-O0`, fails at `-O2`, or fails only after an unrelated function call
   was added. *Cause:* an automatic variable without an initializer holds leftover stack or
   register contents. *Fix:* initialise at the declaration. *Catch it earlier:* build at
   `-O2` with GCC and with Clang; neither compiler alone finds every case.

6. **Multiplying two 16-bit values.**
   *Symptom:* `uint32_t p = a * b;` with `uint16_t a, b` gives wrong results for large
   inputs, differently on different targets. *Cause:* the operands are promoted to `int`,
   not to the type of `p`. With a 16-bit `int` the product wraps; with a 32-bit `int`,
   $65\,535^2$ overflows a *signed* type, which is undefined. *Fix:* widen one operand
   first: `(uint32_t)a * b`. *Catch it earlier:* host unit tests with extreme values under
   `-fsanitize=undefined`.

7. **A forgotten `break`.**
   *Symptom:* two cases run for one input. *Cause:* fall-through is the default behaviour of
   `switch`. *Fix:* end every case with `break` or `return`, and mark the rare deliberate
   fall-through. *Catch it earlier:* `-Wextra` with GCC, `-Wimplicit-fallthrough` with Clang.

8. **Unsuffixed floating constants in firmware.**
   *Symptom:* a control loop takes many times longer than expected and the image grows by
   kilobytes. *Cause:* `3.3` is a `double`; a single-precision FPU cannot help, so the
   compiler calls software floating-point routines. *Fix:* `3.3f`, or integer units.
   *Catch it earlier:* `-Wdouble-promotion`, and look for double-precision helper symbols in
   the `nm` output of the firmware image.

9. **Trusting `scanf`.**
   *Symptom:* an endless loop on bad input, or memory corruption on long input.
   *Cause:* the return value was not checked, so a failed conversion left the same characters
   to be read again; or `%s` had no width. *Fix:* compare the return value with the number
   of conversions, give `%s` a width, or use `fgets` + `strtol`. *Catch it earlier:* feed
   every input routine empty, non-numeric and over-long input in a test.

10. **Changing flags without rebuilding.**
    *Symptom:* a sanitizer or optimisation setting seems to have no effect, or the link fails
    with missing sanitizer symbols. *Cause:* `make` compares timestamps, and flags are not
    files, so old objects are reused. *Fix:* `make clean`, or one build directory per
    configuration as the example Makefiles do for `SAN=1`. *Catch it earlier:* read the
    commands `make` prints; if none appear, nothing was rebuilt.

## In industry

- **C is the implementation language of the layers below applications.** The Linux kernel
  (built as GNU C11 since version 5.18), the FreeRTOS and Zephyr kernels, vendor hardware
  abstraction layers, bootloaders and the C libraries themselves are C. Interviews for
  firmware and systems roles assume the content of this chapter without asking.
- **Real builds are this pipeline, generated.** CMake with Ninja or Make, Zephyr's `west`,
  ESP-IDF's `idf.py` and the kernel's Kbuild all end in the same compile and link commands.
  When a generated build misbehaves, engineers make it print them (`make V=1`, `ninja -v`)
  and reason exactly as in the worked example.
- **Warnings-as-errors and two compilers in CI.** Teams gate merges on `-Wall -Wextra
  -Werror` builds with GCC and Clang, run host unit tests under the sanitizers, and add
  static analysis (`cppcheck`, `clang-tidy`, commercial analysers) on top
  ([chapter 1.12](../12-defensive-c-and-coding-standards/README.md)).
- **Coding standards encode this chapter.** MISRA C:2012 asks for fixed-width typedefs
  instead of the basic types (Directive 4.6), a `break` ending every switch clause (Rule
  16.3) and no recursion (Rule 17.2); rule numbers are quoted from memory and are
  (unverified) against the standard's text. The SEI CERT C Coding Standard covers the same
  ground for security.
- **Size is a tracked metric.** Firmware CI runs `arm-none-eabi-size` and compares against a
  flash and RAM budget; `nm --size-sort` finds what grew. The linker's map file is the
  detailed version of the same information.

## Reading the documentation

**The C standard.** The official text is ISO/IEC 9899:2011. The committee's final public
draft, document **N1570**, is free and is what working engineers cite. It is organised as:
clause 5 *Environment* (translation, execution, limits), clause 6 *Language*, clause 7
*Library*, and annexes. Where to find this chapter's facts:

| Topic | N1570 section |
|---|---|
| Hosted and freestanding conformance, required headers | 4 *Conformance*; 5.1.2.1 and 5.1.2.2 |
| The translation phases | 5.1.1.2 |
| Minimum ranges of the integer types | 5.2.4.2.1 *Sizes of integer types `<limits.h>`* |
| Scope, linkage, storage duration | 6.2.1, 6.2.2, 6.2.4 |
| Integer promotions and the usual arithmetic conversions | 6.3.1.1 and 6.3.1.8 |
| Type of an integer constant | 6.4.4.1 (the table) |
| `sizeof`, shifts, `&&`, the comma operator | 6.5.3.4, 6.5.7, 6.5.13, 6.5.17 |
| Initialization | 6.7.9 |
| `switch` | 6.8.4.2 |
| External definitions, tentative definitions | 6.9 and 6.9.2 |
| `<inttypes.h>`, `<stdint.h>`, `fprintf`, `fscanf` | 7.8, 7.20, 7.21.6.1, 7.21.6.2 |
| Every unspecified, undefined and implementation-defined behaviour, listed | Annex J |

Read it with three keywords in mind. "Shall" in a *Constraints* paragraph means the compiler
must diagnose a violation; "shall" anywhere else means a violation is undefined behaviour
with no diagnostic required; "implementation-defined" sends you to your compiler's manual.
The standard has no precedence table: precedence follows from the grammar in clause 6.5.
For a table, use K&R section 2.12 or cppreference's "C Operator Precedence" page.

**The compiler manual.** In *Using the GNU Compiler Collection*, the chapter "GCC Command
Options" begins with an "Option Summary"; "Options Controlling the Kind of Output" documents
`-E`, `-S`, `-c`, `-o`; "Options to Request or Suppress Warnings" lists exactly what `-Wall`
and `-Wextra` enable; "Options That Control Optimization" defines the `-O` levels. The
chapter "C Implementation-Defined Behavior" answers every "implementation-defined" in the
standard for GCC. Offline, `gcc --help=warnings` lists the warning options and
`gcc -Q --help=optimizers -O2` shows which optimisations a level enables.

**What does *this* target do?** Ask the compiler for its predefined macros:
`echo | cc -dM -E - | grep -E 'SIZEOF|CHAR_UNSIGNED|UINT32_TYPE'` (use `arm-none-eabi-gcc`
in place of `cc` for the Cortex-M answers). The authoritative source is the platform's ABI
document: *Procedure Call Standard for the Arm Architecture* for Cortex-M, the *System V
Application Binary Interface, AMD64 Architecture Processor Supplement* for x86-64 Linux.

**Make and the binary utilities.** In the *GNU Make Manual* read "An Introduction to
Makefiles", then "Writing Rules" (rule syntax, phony targets) and, in "Using Implicit Rules",
the sections on pattern rules and "Automatic Variables". `make -p` prints every built-in rule and variable, which is how you discover
that `CC` defaults to `cc`. `nm`, `objdump` and `size` are documented in *GNU Binary
Utilities* and in `man nm`, `man objdump`, `man size`. Library functions are in section 3 of
the manual pages: `man 3 printf`, `man 3 scanf`, `man 3 strtol`.

## Practical lab

In [lab.md](lab.md) you build a small tick-time library and command-line tool from an empty
Makefile: you make a header self-contained and guarded, implement overflow-safe conversions
between milliseconds and timer ticks (including a timeout test that survives counter
wrap-around), write the `scanf`/`printf` front end, and write the Makefile whose incremental
decisions the self-check interrogates with `make -n -W`. The skeleton is in `lab/`; `make
test` there fails until your work is complete. Plan two to three hours.

## Exercises

Twelve exercises, from stage-identification and predict-the-output to a build-policy design
task, are in [exercises.md](exercises.md). Worked solutions are kept separately in
`solutions/` (start with `solutions/solutions.md`); attempt each exercise on paper and at the
compiler before opening them.

## Knowledge check

[quiz.yaml](quiz.yaml) holds 14 questions. Run it with
`eng quiz tb-1-01-c-foundations-and-build-process`, and review the deck in
[flashcards.yaml](flashcards.yaml) afterwards.

## Interview questions

Model answers are in [interview.yaml](interview.yaml).

1. Walk me through everything that happens between typing `gcc main.c util.c -o app` and
   having an executable.
2. What is the difference between a declaration and a definition? What belongs in a header,
   and what happens if you define a global variable in one?
3. One build fails with `undefined reference to 'foo'` and another with `multiple definition
   of 'bar'`. How do you diagnose each?
4. Why does firmware use `uint32_t` instead of `int` or `unsigned long`? What does the
   standard guarantee about `int`, and how do you print a `uint32_t` portably?
5. What is wrong with `if (status & READY == 0)`, and what does `uint8_t a = 200, b = 100;`
   followed by `a + b > 255` evaluate to?
6. What is the value of a variable you did not initialize? Cover globals, static locals,
   ordinary locals and `malloc`, and say what a microcontroller's startup code has to do
   with it.
7. How does `make` decide what to rebuild? A colleague changed a struct in a header and the
   firmware crashes until someone runs `make clean`. Explain.
8. Why, mechanically, is `printf("%d", x)` undefined behaviour when `x` is a `double` or a
   `long long`? How do you prevent it?
9. Your code works at `-O0` and fails at `-O2`. What do you suspect, and how do you
   investigate?
10. You know C++. What changes when you write C: references, `void *` and `malloc`, `f()`,
    struct tags, `const`?

## Summary

- A build is four stages: preprocess (text), compile (one typed translation unit to
  assembly), assemble (to an object file with sections, symbols and relocations), link
  (resolve names, lay out, patch addresses). `-E`, `-S` and `-c` stop after the first three;
  `nm`, `objdump -d -r` and `size` show the results.
- The compiler checks types within one translation unit; the linker matches names with no
  types. Headers carry declarations so that both sides see the same ones; each external name
  needs exactly one definition, in a source file.
- The standard guarantees minimum ranges only. Use `<stdint.h>` types where width matters,
  `size_t` for sizes, `char` for text only, and remember that operands narrower than `int`
  are promoted.
- Bitwise and shift operators have surprising precedence: parenthesise them. Precedence is
  grouping, not evaluation order; only `&&`, `||`, `?:` and `,` are sequenced.
- Static storage starts at zero; automatic and `malloc` storage is indeterminate; a partial
  initializer zeroes the rest. On a microcontroller, startup code is what makes the first
  statement true.
- `printf` and `scanf` trust the format string completely. Match conversions to argument
  types with `<inttypes.h>`, check every `scanf` return value, and let `-Wformat` help.
- `-std=c11 -Wall -Wextra -Wpedantic -Werror` is policy: one dialect, and no ignored
  warnings. Build with two compilers and at the shipping optimisation level.
- `make` rebuilds a target when it is missing or older than a prerequisite, and knows only
  the edges you wrote. Missing header edges and changed flags are the classic failures.
- From C++, leave behind references, overloading, RAII, implicit type names for structs and
  `f()`; adopt pointers for out-parameters, explicit cleanup, `f(void)`, designated
  initializers and uncast `malloc`.

## References

- ISO/IEC 9899:2011, *Information technology — Programming languages — C* (C11). Public
  final draft N1570: <https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf>. Sections
  as listed under "Reading the documentation".
- B. W. Kernighan and D. M. Ritchie, *The C Programming Language*, 2nd edition: chapters 1–4;
  section 2.12 "Precedence and Order of Evaluation"; Appendix A (reference manual).
- J. Gustedt, *Modern C*: the introductory levels cover the same ground with C11/C17 idioms.
- R. E. Bryant and D. R. O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd
  edition: chapter 2 (integer and floating-point representation) and chapter 7 "Linking".
- J. R. Levine, *Linkers and Loaders*: symbols, relocation and object-file formats in depth.
- *Using the GNU Compiler Collection (GCC)*: "Options Controlling the Kind of Output"
  <https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html>; "Options to Request or Suppress
  Warnings" <https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html>; "Options That Control
  Optimization" <https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html>; "C
  Implementation-Defined Behavior" <https://gcc.gnu.org/onlinedocs/gcc/C-Implementation.html>.
- *Clang Compiler User's Manual* <https://clang.llvm.org/docs/UsersManual.html>;
  *AddressSanitizer* <https://clang.llvm.org/docs/AddressSanitizer.html>;
  *UndefinedBehaviorSanitizer* <https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html>.
- *GNU Make Manual* <https://www.gnu.org/software/make/manual/make.html>: "An Introduction to
  Makefiles", "Writing Rules", "Automatic Variables".
- *GNU Binary Utilities* <https://sourceware.org/binutils/docs/binutils/>: `nm`, `objdump`,
  `size`.
- cppreference, C reference: "C Operator Precedence"
  <https://en.cppreference.com/w/c/language/operator_precedence>; "Fixed width integer types"
  <https://en.cppreference.com/w/c/types/integer>; `printf`
  <https://en.cppreference.com/w/c/io/fprintf>.
- Arm, *Procedure Call Standard for the Arm Architecture* (AAPCS32): sizes and signedness of
  the fundamental types on Cortex-M (cited by title).
- MISRA, *MISRA C:2012 — Guidelines for the use of the C language in critical systems*
  (cited by title; rule numbers in this chapter are (unverified) against the text).
- Linux kernel documentation, "Programming Language" (the C dialect the kernel is built
  with) <https://docs.kernel.org/process/programming-language.html>.
