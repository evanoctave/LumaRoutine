---
id: tb-1-02-pointers-arrays-strings
title: Pointers, arrays and strings
type: chapter
domain: c
tags: [pointers, arrays, strings, pointer-arithmetic, const, restrict, string-h, parsing, addresssanitizer]
difficulty: 3
status: draft
prerequisites: [tb-1-01-c-foundations-and-build-process]
next: [tb-1-03-memory-model-stack-heap-static]
verified: "examples, exercise solutions, lab skeleton and lab reference solution built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror) on Linux x86-64 and run, also under -fsanitize=address,undefined; all program output, compiler diagnostics and sanitizer reports in the text are pasted from those runs (reports from gcc 13.3); assembly from gcc 13.3 -O2; not built on macOS or arm64; nothing hardware-tested"
updated: 2026-12-22
---

# 1.02 — Pointers, arrays and strings

> **Why this matters**
> A C pointer is an address and a type, and nothing else: no length, no owner, no validity flag.
> Every buffer overflow, every dangling reference and most firmware crashes you will debug come
> from code that assumed one of those missing pieces. This chapter builds the exact model the
> language uses, so that you can say for any expression what it points at, how many bytes it may
> touch, and who guaranteed that.

## Learning objectives

After this chapter you can:

- state, for any expression built from `&`, `*`, `[]`, `+` and `-`, its type, its value and
  whether evaluating it is defined;
- compute by hand the address produced by pointer arithmetic and multi-dimensional indexing;
- explain array decay and its three exceptions, and design interfaces that keep the length;
- tell `char s[]` from `char *s`, `arr` from `&arr`, an array of pointers from a pointer to an
  array, and read or write any declaration that combines them with `const`;
- use `void *` correctly, including the alignment requirement when converting back;
- name the hazard of each common `<string.h>` function and write the bounded alternative,
  including `strtol` with complete error checking;
- say what `restrict` promises and what the strict aliasing rule assumes;
- read an AddressSanitizer report and map it to its bug class;
- write and test a parser that never touches memory outside the lengths it was given.

## Prerequisites and where this leads

You need [1.01 — C foundations and the build process](../01-c-foundations-and-build-process/README.md):
types, expressions, functions, compiling with warnings. Where C differs from the C++ you know,
the text says so.

This chapter stays on the *language* side. Where objects live and how long is
[1.03 — The memory model](../03-memory-model-stack-heap-static/README.md); `malloc` and ownership
are [1.04](../04-dynamic-memory-management/README.md); undefined behaviour and strict aliasing in
full are [1.07](../07-undefined-behavior-and-integer-rules/README.md); pointers to functions are
[1.09](../09-function-pointers-callbacks-state-machines/README.md). The first firmware payoff is
[4.03 — Memory-mapped I/O and registers](../../04-embedded-systems/03-memory-mapped-io-and-registers/README.md),
where a register is simply an object at a fixed address.

## 1. Objects, addresses and lvalues

C describes memory in terms of **objects**: an object is a region of data storage whose contents
can represent values (C11 §3.15). A variable is an object with a name; an array element, a struct
member and a block returned by `malloc` are objects without names of their own. Every object has
five properties, and every pointer bug is a wrong assumption about one of them:

| Property | Meaning | Determined by |
|---|---|---|
| size | number of bytes (`sizeof`) | the type |
| type | how the bytes are interpreted | the declaration |
| address | where the first byte is | compiler, linker or allocator |
| alignment | which addresses are permitted (`_Alignof`) | the type |
| lifetime | when the storage is reserved | the storage duration (chapter 1.03) |

An **lvalue** is an expression that designates an object: `x`, `a[i]`, `*p`, `s.member`,
`p->member`. `x + 1` and `&x` produce a value but designate no object, so they cannot be assigned
to and have no address. Where a value is needed, an lvalue's bytes are read and interpreted
according to its type; on the left of `=` nothing is read and the lvalue only says where to
store.

The address-of operator `&` takes an lvalue and yields the address of its object. The indirection
operator `*` takes an address and yields an lvalue designating the object there. That is the
whole mechanism:

```c
/* examples/01_object_model.c (excerpt) */
int   x  = 0x11223344;
int  *p  = &x;  /* p holds the address of x      */
int **pp = &p;  /* pp holds the address of p     */

*p = 0x55667788; /* write to x without naming x */
```

```text
$ make run            # in examples/; addresses differ on every run
sizeof(int)=4  sizeof(int *)=8  sizeof(char *)=8  sizeof(int **)=8
x   at 0x7ffdc05b0aa4, 4 bytes: 44 33 22 11
p   at 0x7ffdc05b0aa8, 8 bytes: a4 0a 5b c0 fd 7f 00 00
pp  at 0x7ffdc05b0ab0, 8 bytes: a8 0a 5b c0 fd 7f 00 00
&x = 0x7ffdc05b0aa4   p  = 0x7ffdc05b0aa4   *p   = 0x11223344
&p = 0x7ffdc05b0aa8   pp = 0x7ffdc05b0aa8   **pp = 0x11223344
after *p = 0x55667788:   x = 0x55667788
```

Read the byte dumps. `p` is itself an object, eight bytes long here, whose bytes are the address
of `x` stored least-significant byte first (byte order: chapter 1.05). `pp` is an object whose
bytes are the address of `p`.

```mermaid
flowchart LR
    pp["pp : int **<br/>at 0x…0ab0 (8 bytes)<br/>value 0x…0aa8"] -->|"*pp"| p["p : int *<br/>at 0x…0aa8 (8 bytes)<br/>value 0x…0aa4"]
    p -->|"*p"| x["x : int<br/>at 0x…0aa4 (4 bytes)<br/>value 0x11223344"]
```

## 2. What a pointer value is

A pointer value is an address *together with a type that exists only at compile time*. The address
is what the pointer's bytes hold. The type `T *` tells the compiler three things about `*p`: how
many bytes to access (`sizeof(T)`), how to interpret them, and what alignment to assume. The last
line of the same program shows two pointers holding one address and yielding different values,
because `*b` reads one byte and `*p` reads four:

```text
(void *)b == (void *)p: 1,  *b = 0xfe,  *p = 0xbadcafe
```

Pointer size belongs to the platform, not the pointee: 8 bytes on x86-64 and arm64, 4 on a
Cortex-M4. On a microcontroller the stored value is the bus address itself, which is why firmware
can reach a peripheral by converting an integer to a pointer: on the STM32F446,
`*(volatile uint32_t *)0x40020014` designates the GPIOA output data register (`GPIOA_BASE` plus
offset 0x14 in the vendored `stm32f446xx.h`). Integer/pointer conversions are
implementation-defined (C11 §6.3.2.3p5–6); `uintptr_t` is the integer type meant for them.

A pointer holds one of four kinds of value, and only the first may be dereferenced:

1. the address of a live object of a compatible type;
2. the address one past the last element of an array (section 3);
3. a **null pointer**, guaranteed to compare unequal to every object;
4. an **invalid** value: never initialised, or the address of an object whose lifetime has ended
   (a *dangling* pointer).

Nothing in the pointer's bytes distinguishes kind 1 from kind 4; no `is_valid(p)` can be written.
Validity is a fact about the program's history that you maintain by construction: initialise
every pointer, and never keep one longer than its target lives.

## 3. Pointer arithmetic, comparison and subtraction

Adding an integer to a pointer moves it by whole elements. For `T *p` and integer `n`:

$$\text{address}(p + n) = \text{address}(p) + n \cdot \text{sizeof}(T)$$

With an `int` array at `0x7ffe50f61f10` (the run in section 4), `a + 1` is
`0x7ffe50f61f10 + 1·4 = 0x7ffe50f61f14` and `a + 3` is `…f10 + 12 = …f1c`. The same `+ 1` moves a
different number of bytes for each element type:

```text
char:          +1 moves 1 byte(s)
int32_t:       +1 moves 4 byte(s)
double:        +1 moves 8 byte(s)
struct sample: +1 moves 8 byte(s)
```

Subscripting is defined by this arithmetic: `a[i]` *means* `*(a + i)` (C11 §6.5.2.1p2). That is
why indices start at zero, and why the absurd-looking `2[v]` compiles: it is `*(2 + v)`.

**The validity rule.** Pointer arithmetic is defined only when the starting pointer and the result
both point into the same array object, or one element past its end (C11 §6.5.6p8); a single
object counts as an array of one. For `int a[4]`, `a + 0` … `a + 4` exist; `a + 4` may be computed
and compared but not dereferenced; `a + 5` and `a - 1` are undefined behaviour *at the addition*,
dereferenced or not. Compilers rely on this: a "wraparound check" such as `if (p + len < p)` may
legally be deleted by the optimiser. Check lengths with integers (`len > size`), not with
out-of-range pointers.

The one-past-the-end pointer makes half-open ranges `[begin, end)` work, as in C++:

```c
/* examples/02_pointer_arithmetic.c (excerpt) */
const int32_t *begin = v;
const int32_t *end   = v + ARRAY_LEN(v);
for (const int32_t *it = begin; it != end; ++it) {
    sum += *it;
}
```

**Subtraction.** `q - p` is defined when both point into the same array (or one past it) and
yields the number of *elements* between them as the signed type `ptrdiff_t` from `<stddef.h>`
(printed with `%td`; sizes are `size_t`, printed with `%zu`):

```text
last - first = 3 element(s), 12 byte(s)
first - last = -3
```

**Comparison.** `==` and `!=` work on any two pointers of compatible type. `<`, `<=`, `>`, `>=`
are defined only within one array or struct (C11 §6.5.8p5); to order unrelated addresses, as an
allocator must, convert both to `uintptr_t`.

Pointer plus pointer does not exist, nor does arithmetic on `void *` (no element size); GCC
accepts the latter as an extension that `-Wpedantic` reports.

Walking backwards is where the validity rule bites: `for (p = end - 1; p >= begin; p--)` forms
`begin - 1` on its last decrement. Test first, then decrement: `for (it = end; it != begin; ) { --it; … }`.

## 4. Arrays and decay

An array of `N` elements of type `T` is `N` objects of type `T` laid end to end, with no header
and no stored length: `sizeof a` is `N * sizeof(T)`, known only to the compiler and only where the
array's declaration is visible.

The rule behind most confusion in C (C11 §6.3.2.1p3): **an expression of array type is converted
to a pointer to the array's first element**, except in three places:

1. as the operand of `sizeof` — `sizeof a` is the size of the whole array;
2. as the operand of unary `&` — `&a` is a pointer to the whole array;
3. as a string literal initialising a character array — `char s[] = "abc";` copies.

Everywhere else, including when passed to a function or subscripted, `a` silently becomes
`&a[0]`. This is called **decay**. (Draft N1570 lists `_Alignof` as a fourth exception, a
drafting slip: `_Alignof` takes a type name.)

```text
sizeof a       = 16   (whole array: exception 1, no decay)
sizeof &a[0]   = 8   (a pointer)
type of a      (decayed) : int *
type of &a     (no decay): int (*)[4]
a      = 0x7ffe50f61f10   a + 1  = 0x7ffe50f61f14   (+4 bytes)
&a     = 0x7ffe50f61f10   &a + 1 = 0x7ffe50f61f20   (+16 bytes)
```

`a` and `&a` are the same address with different types: `a + 1` steps over one `int`, `&a + 1`
over the entire array. An array is *not* a pointer: it stores no address and cannot be assigned
to. It merely converts to one.

### Arrays as function parameters

A parameter cannot have array type. If you write one, the compiler rewrites it to a pointer (C11
§6.7.6.3p7): `void f(int a[4])`, `void f(int a[])` and `void f(int *a)` declare the same function
and the `4` is discarded. Inside, `sizeof a` is the size of a pointer:

```text
calling sizeof_inside_callee(a):
  in callee: type of a is int *
  sizeof a in callee = 8   (a pointer; the caller's array is 16 bytes)
```

gcc 13 on `memset(a, 0, sizeof(a))` in a function declared with `int a[16]`:

```text
warning: 'sizeof' on array function parameter 'a' will return size of 'int *' [-Wsizeof-array-argument]
```

The usual element-count macro `ARRAY_LEN(a)`, defined as `sizeof(a) / sizeof((a)[0])`, has the
same blind spot: applied to a pointer it computes `8 / 4 = 2`. The language permits it; gcc and
clang warn (`-Wsizeof-pointer-div`).

### Passing lengths

Since the callee receives only an address, the length must travel by another route. Choosing the
route is the central design decision of every C interface that touches a buffer:

- **Explicit count**: `long sum(const int *a, size_t n)`. The honest signature; any sub-range is
  `sum(a + 1, 2)`. Always say whether `n` counts elements or bytes: passing `sizeof a` where
  `ARRAY_LEN(a)` was meant is a classic overflow (exercise 12).
- **Sentinel**: data ends at a marker (`'\0'` for strings, a null pointer for `argv`). Compact,
  but the length costs a scan, the marker cannot occur in the data, and a missing marker means an
  unbounded read.
- **Fixed by contract**: "fills exactly 6 bytes". Fine for truly fixed formats such as a MAC
  address, a trap elsewhere.

Arrays cannot be assigned, returned, or compared with `==` (that compares decayed addresses).
Wrapping one in a `struct` restores copying.

## 5. Pointer or array? The cases that look alike

### `char s[]` versus `char *s`

```c
char        arr[] = "hello";  /* examples/07_strings.c */
const char *lit   = "hello";
```

These create different things. `arr` is an array of 6 `char` in the function's own storage,
initialised by copying the literal. `lit` is an 8-byte pointer holding the address of the literal
itself, which lives in static read-only storage.

```mermaid
flowchart LR
    subgraph frame["automatic storage of the function"]
        arr["arr : char[6]<br/>h e l l o NUL<br/>writable, sizeof = 6"]
        lit["lit : const char *<br/>sizeof = 8"]
    end
    subgraph ro["static read-only data (.rodata; flash on a microcontroller)"]
        s["h e l l o NUL<br/>the literal"]
    end
    lit -->|"holds its address"| s
    s -.->|"bytes copied at initialisation"| arr
```

```text
sizeof arr=6  strlen(arr)=5  sizeof lit=8  strlen(lit)=5
arr="Jello"  lit="hello"
```

`arr[0] = 'J'` is fine. Writing through a pointer to a literal is undefined behaviour (C11
§6.4.5p7): a `Segmentation fault` on Linux when tested for this chapter, since the literal sits
in a read-only page. For historical reasons a literal has type `char[N]`, not `const char[N]`, so
`char *p = "boot";` compiles silently. Always declare pointers to literals `const char *`;
`-Wwrite-strings` makes gcc and clang enforce it.

The distinction crosses files too: defining `char name[32];` in one file and declaring
`extern char *name;` in another links, then treats the first 8 characters as an address.

### Pointers to arrays, arrays of pointers

`[]` binds tighter than `*`, so parentheses decide which you get:

| Declaration | Meaning | `sizeof` on x86-64 |
|---|---|---|
| `int *ptrs[4];` | array of 4 pointers to `int` | 32 |
| `int (*whole)[4];` | pointer to an array of 4 `int` | 8 |

A pointer to an array is what `&a` produces and what a two-dimensional array decays to.

### Multi-dimensional arrays

`int grid[3][4]` is an array of 3 elements, each an array of 4 `int`. Arrays have no gaps, so the
12 `int`s are contiguous, row after row (**row-major order**). For `T m[R][C]` at address `base`:

$$\text{address}(m[i][j]) = \text{base} + (i \cdot C + j) \cdot \text{sizeof}(T)$$

For `grid[2][1]` with 4-byte `int`: $(2 \cdot 4 + 1) \cdot 4 = 36$ bytes from the start, as
measured:

```text
sizeof grid=48  sizeof grid[0]=16  sizeof grid[0][0]=4
row 0 offsets:  0  4  8 12
row 1 offsets: 16 20 24 28
row 2 offsets: 32 36 40 44
row+1 is 16 bytes after row;  (*(row + 2))[1] = 21;  row[2][1] = 21
```

The formula needs `C`, the row length, but never `R`. Hence a 2-D array parameter must spell out
every dimension except the first: `long sum_grid(const int (*grid)[COLS], size_t rows)`. `grid`
decays to a pointer to its first *row*, and `grid[r][c]` is `*(*(grid + r) + c)`. `grid[0][5]` is
undefined although its address lies inside the array: the arithmetic left its row.

An `int **` is **not** compatible with a 2-D array: it expects a pointer to *pointers*, and
dereferencing it would interpret `int` data as an address. Compilers reject the mix-up
(`-Wincompatible-pointer-types`); a cast only hides the crash. The two are different data
structures:

```mermaid
flowchart TB
    subgraph A["int grid[3][4] : one object, 48 bytes, one memory access per element"]
        direction LR
        g0["row 0<br/>bytes 0–15"] --- g1["row 1<br/>bytes 16–31"] --- g2["row 2<br/>bytes 32–47"]
    end
    subgraph B["int *rows[3] : 3 pointers (24 bytes) plus 3 separate arrays, two accesses per element"]
        direction LR
        r0["rows[0]"] --> a0["4 ints"]
        r1["rows[1]"] --> a1["4 ints"]
        r2["rows[2]"] --> a2["any length: rows may differ"]
    end
```

Likewise for text: `const char *names[] = {"red", "green", "blue"}` is 3 pointers to literals,
while `char table[][6] = {…}` is 18 bytes of characters and no pointers.

### Pointer to pointer

A `T **` is the address of a pointer. It has two everyday uses.

*Output parameters.* Arguments are passed by value, so a function can change the caller's pointer
only when given that pointer's address:

```c
/* examples/04_layouts.c (excerpt) */
static bool find_char(const char *s, char wanted, const char **where);
…
const char *eq = NULL;
if (find_char(msg, '=', &eq)) { /* eq now points into msg */ }
```

`strtol`'s `char **endptr` (section 8) is the same pattern.

*Decayed arrays of pointers.* `main`'s `char **argv` points to the first element of an array of
`char *`. The array has `argc + 1` elements and the last is a null pointer (C11 §5.1.2.2.1), so
it can be walked by count or by sentinel:

```text
argc=3
  argv[1] = "alpha"
  argv[2] = "beta"
```

## 6. `const`, reading declarations, and `typedef`

### The four combinations

`const` applies to whatever is immediately to its left; if nothing is there, to what is on its
right. Reading right to left turns the declaration into English:

| Declaration | Read right to left | `*p = …` | `p = …` |
|---|---|---|---|
| `char *p` | pointer to char | allowed | allowed |
| `const char *p` (or `char const *p`) | pointer to const char | error | allowed |
| `char *const p` | const pointer to char | allowed | error |
| `const char *const p` | const pointer to const char | error | error |

A pointer-to-const restricts *that access path*, not the object: `const char *p2 = buf;` forbids
writing through `p2` while `buf` stays writable by name. Converting `char *` to `const char *` is
therefore implicit and always safe. The reverse needs a cast, and writing through the result is
undefined if the object itself was defined `const`.

Use it in every interface: a `const T *` parameter promises the caller that the function only
reads, accepts literals and flash-resident tables, and lets the compiler enforce the promise. One
caution from C++: `const int n = 4;` is not a constant expression in C.

### Reading declarations

C declarations follow one principle: **the declaration looks like the use**. `int *ptrs[4];` says
that the expression `*ptrs[4]` is an `int`. `[]` is applied before `*`, so `ptrs` is indexed first
(an array) and the element is then dereferenced (of pointers). The mechanical version, the
right-left or spiral rule:

1. Start at the name.
2. Go right while you can: `[N]` reads "array of N", `(params)` reads "function taking … returning".
3. At a `)` or the end, go left: `*` reads "pointer to"; a qualifier applies to what it follows.
4. Step out of the parentheses and repeat, ending with the type on the far left.

| Declaration | Reading |
|---|---|
| `char *names[8];` | array of 8 pointers to char |
| `char (*line)[80];` | pointer to array of 80 char |
| `char *(*find)(const char *, int);` | pointer to function (const char *, int) returning pointer to char |
| `void (*handlers[4])(int);` | array of 4 pointers to function (int) returning void |
| `const char *const *args;` | pointer to const pointer to const char |
| `size_t (*pick(int which))(const char *);` | function (int) returning pointer to function (const char *) returning size_t |

The program `cdecl` translates both ways; interviews expect it by eye.

### `typedef`

`typedef` names a type; it creates no new type. Its best use is naming one layer of a declaration
so the rest reads left to right. The last table row becomes:

```c
/* examples/05_const_and_typedef.c (excerpt) */
typedef size_t (*measure_fn)(const char *);
static measure_fn pick(int which);
```

Do not hide a *data* pointer in a typedef: with `typedef struct node *node_t;`, `const node_t n`
makes the pointer const, not the node.

## 7. `void *`, `NULL`, and alignment

### `void *`: an address with the type removed

`void *` has no pointee type: it cannot be dereferenced and has no arithmetic. It can hold any
object pointer. Conversion to and from `void *` is implicit in C, and a round trip yields the
original pointer (C11 §6.3.2.3p1). (C++ requires a cast *from* `void *`; in C the cast is noise.)

This is C's only mechanism for generic code: `memcpy`, `qsort`, every callback API with a
"context" pointer. The price is that the compiler stops checking; the callee is told the size
separately and converts back to a type on its own authority:

```c
/* examples/06_void_and_alignment.c (excerpt) */
static int compare_u16(const void *lhs, const void *rhs)
{
    const uint16_t *a = lhs;   /* the callback is the one place that knows the type */
    const uint16_t *b = rhs;
    return (*a > *b) - (*a < *b);
}
…
qsort(readings, n, sizeof readings[0], compare_u16);
```

Were `readings` an array of `uint32_t` with the comparator unchanged, this would compile without a
warning and sort garbage.

### `NULL`

A **null pointer** compares unequal to the address of any object or function. `NULL` and a
literal `0` in pointer context both produce one; `if (p)` means `if (p != NULL)`. Functions
returning pointers use it for "nothing" (`strchr`, `malloc`, `fopen`), so test every such result.

Dereferencing it is undefined. On Linux and macOS that is reliably a crash, because address 0 is
never mapped. A microcontroller grants no such favour: a Cortex-M starts with its vector table at
address 0, whose first word is the initial stack pointer, so a null read typically returns a
plausible number and execution continues (not hardware-tested here).

### Alignment

Every type has an alignment requirement: its objects may start only at multiples of it.

```text
alignment: char=1  uint16_t=2  uint32_t=4  double=8  max_align_t=16
```

Converting a pointer to a type whose alignment the address does not satisfy is undefined at the
conversion (C11 §6.3.2.3p7), before any dereference. It happens whenever bytes are reinterpreted,
typically a field at an odd offset in a received packet:

```c
const uint32_t *field = (const uint32_t *)(packet + 1);  /* bugs/bug_misaligned.c */
```

```text
bugs/bug_misaligned.c:18:12: runtime error: load of misaligned address 0x55aea8a730a1 for type 'const uint32_t', which requires 4 byte alignment
```

Hardware reactions differ: x86-64 executes the load; a Cortex-M3/M4 executes simple unaligned
loads but faults on some instructions, and on all when `SCB->CCR.UNALIGN_TRP` is set; a Cortex-M0
takes a HardFault (Armv6-M and Armv7-M Architecture Reference Manuals; not hardware-tested here).
The cast also breaks the aliasing rule of section 9. The portable way to read a value from
arbitrary bytes is to copy them into a typed object:

```c
/* examples/06_void_and_alignment.c (excerpt) */
uint32_t v;
memcpy(&v, p, sizeof v);   /* no alignment requirement; compiles to one load where that is legal */
```

`unsigned char` has alignment 1 and may inspect any object, which is why the byte-wise
`dump_bytes` and `mem_swap` in the examples are always valid.

## 8. Strings

### A convention, not a type

C has no string type. The library defines a **string** as a contiguous sequence of characters
terminated by and including the first null character (C11 §7.1.1p1): value 0, written `'\0'`,
called NUL — a character, not the pointer `NULL`. A string of length `n` needs `n + 1` bytes.

The length is stored nowhere, and every hazard below follows from that:

- finding the length (`strlen`) scans the whole string;
- a string cannot contain a zero byte, so it cannot carry binary data;
- a function handed a `char *` cannot know how much storage is behind it, and if the terminator
  is missing it reads or writes until something else stops it.

A **string literal** such as `"hello"` creates an unnamed static array of `char`, terminator
included (`sizeof "hello"` is 6). Adjacent literals are concatenated (`"ab" "cd"` is `"abcd"`).

### What each library function trusts

Each function is correct only if an unstated assumption holds.

| Function | It assumes | If not |
|---|---|---|
| `strlen(s)` | `s` is terminated | reads past the buffer |
| `strcpy(d, s)` | `d` has `strlen(s) + 1` bytes | writes past `d` |
| `strcat(d, s)` | `d` is terminated, with room for both | writes past `d`; rescans `d` each call |
| `strncpy(d, s, n)` | you know it may not terminate | `strlen(s) >= n`: **no terminator**; else zero-fills the rest |
| `strncat(d, s, n)` | `n` is the most characters to *append* | not the size of `d`; writes up to `n + 1` bytes |
| `sprintf(d, …)` | `d` fits any output | writes past `d` |
| `gets(buf)` | the line fits | unbounded write; removed in C11 |
| `strtok(s, delims)` | `s` is writable, no other tokenising in progress | modifies input, hidden static state, skips empty fields |
| `atoi(s)` | a valid number that fits in `int` | 0 for garbage; out of range is undefined |

`strncpy` is not "the safe `strcpy`". It was designed to fill fixed-width, zero-padded fields
that are *not* strings (the C99 Rationale names directory entries), and behaves accordingly:

```text
strncpy "abc":          a  b  c \0 \0 \0 \0 \0
strncpy "abcdefghij":   a  b  c  d  e  f  g  h
```

Line one shows the padding; line two, eight bytes and no terminator: not a string. With the
source length visible at compile time gcc rejects this
(`'__builtin_strncpy' output truncated copying 8 bytes from a string of length 10
[-Werror=stringop-truncation]`); with a run-time length nothing warns.

### Patterns that work

**Carry the length.** Pass `(pointer, size)` together; compute a length once and keep it.

**Format with `snprintf`.** `snprintf(dst, size, fmt, …)` writes at most `size - 1` characters
and always terminates when `size > 0`. It returns the length the complete output *would* have
had, so one comparison detects truncation:

```c
/* examples/07_strings.c (excerpt) */
int written = snprintf(dst, dst_size, "%s", src);
return written >= 0 && (size_t)written < dst_size;   /* true: all of src fitted */
```

```text
snprintf id=1234567:    i  d  =  1  2  3  4 \0
snprintf returned 10, buffer holds 7 chars -> truncated: yes
```

**Decide what truncation means.** A truncated path or command is a different, wrong value. Either
fail and store nothing (the worked example) or truncate deliberately and tell the caller (the
lab's `sk_copy`). Never truncate silently.

**Copy known lengths with `memcpy`, then terminate.** Once `n < size` is checked,
`memcpy(dst, src, n); dst[n] = '\0';` is the fastest and clearest form.

**Print unterminated text with a precision.** `printf("%.*s", (int)len, ptr)` prints at most
`len` characters; the precision must be an `int`.

Two families look like the answer and are not portable: BSD's `strlcpy`/`strlcat` (on macOS; in
glibc only since 2.38) and the optional `_s` functions of C11 Annex K, which glibc and macOS
lack. Writing your own bounded copy is normal firmware practice, and the lab's first task.

A last trap: the `<ctype.h>` classifiers (`isdigit`, `tolower`, …) require an argument
representable as `unsigned char` (C11 §7.4p1). Where plain `char` is signed, a byte above 0x7F is
negative and passing it is undefined. Write `isdigit((unsigned char)c)`.

### Parsing numbers with the `strtol` family

`long strtol(const char *s, char **endptr, int base)` and its siblings (`strtoul`, `strtoll`,
`strtod`, …) are the only standard conversions that can say what went wrong. `strtol` skips
leading white space, accepts a sign, converts as many digits as are valid in `base` (0 means
decimal, `0x` hex or leading-`0` octal), and stores in `*endptr` the address of the first
character it did not consume. Failure arrives through three channels, all of which must be
checked:

```mermaid
flowchart TD
    A["errno = 0<br/>v = strtol(text, &amp;end, base)"] --> B{"end == text ?"}
    B -- yes --> E1["reject: no digits were found"]
    B -- no --> C{"*end is not NUL ?"}
    C -- yes --> E2["reject: characters left over<br/>(or continue parsing at end)"]
    C -- no --> D{"errno == ERANGE ?"}
    D -- yes --> E3["reject: value does not fit in long<br/>(v is LONG_MAX or LONG_MIN)"]
    D -- no --> F{"lo <= v <= hi ?"}
    F -- no --> E4["reject: outside what this field allows"]
    F -- yes --> OK["accept v"]
```

`errno` must be cleared *before* the call; success does not reset it. `parse_long` in
`examples/07_strings.c` implements the first three checks:

```text
parse_long("115200") = 115200
parse_long("0x1F") = 31
parse_long("") rejected
parse_long("12ab") rejected
parse_long("abc") rejected
parse_long("99999999999999999999") rejected
parse_long(" 7") = 7
atoi("12ab")=12  atoi("abc")=0   (atoi cannot report either problem)
```

Three holes remain. Leading white space is accepted (`" 7"`), which matters for strict protocols.
`strtoul` accepts a minus sign and returns the negated value as unsigned, so `strtoul("-1", …)`
is `ULONG_MAX` without error. And `long` is 64 bits on Linux and macOS but 32 on a Cortex-M, so
always finish with an explicit range check against the limits your field really has (the fourth
diamond) instead of relying on `ERANGE`.

### `memcpy` versus `memmove`

Both copy `n` bytes. `memcpy` requires that source and destination do not overlap; otherwise the
behaviour is undefined (C11 §7.24.2.1). `memmove` is defined for overlap and behaves as if the
bytes went through a temporary buffer (§7.24.2.2). The difference is the direction of copying.
Shift six bytes two places right within one buffer:

```text
index        0 1 2 3 4 5 6 7 8 9
before       0 1 2 3 4 5 6 7 8 9
source       [---------]             bytes 0..5
destination      [---------]         bytes 2..7

memmove(a + 2, a, 6)      -> 0101234589     copies from the high end down: each
                                            source byte is read before it is overwritten
forward_copy(b + 2, b, 6) -> 0101010189     low to high: byte 2 was overwritten with
                                            '0' before it was read, and the error repeats
```

Both result lines are real output; `forward_copy` is a low-to-high loop standing in for what
`memcpy` is *allowed* to do. Use `memmove` whenever both ranges may lie in one buffer (removing
consumed bytes from the front of a receive buffer), `memcpy` for distinct objects.

## 9. `restrict`, and a first look at strict aliasing

Two pointers **alias** when they can reach the same object. This matters to the compiler because a
store through one may change what a load through the other sees; unless it can prove otherwise,
it must reload.

```c
/* examples/08_restrict.c (excerpt) */
void add_to_both(int *a, int *b, const int *k)
{
    *a += *k;
    *b += *k;
}
```

If the caller passes the same address for `a` and `k`, the first statement changes `*k` and the
second must use the new value; the example prints `aliased (a == k), no restrict: v=10 y=12`. So
`*k` has to be read twice.

`restrict` (C99) removes that obligation. It is a promise from the programmer: *for the lifetime
of this pointer, any object that is modified and accessed through it is accessed only through it*
(C11 §6.7.3.1). With all three parameters `restrict`, one read suffices. The assembly from
`make asm` (gcc 13.3 `-O2`, x86-64; shown side by side, the `endbr64` marker at the top of each
function left out) differs in exactly that instruction. `(%rdx)` is the memory `k` points to:

```text
add_to_both:                      add_to_both_restrict:
    movl  (%rdx), %eax                movl  (%rdx), %eax
    addl  %eax, (%rdi)                addl  %eax, (%rdi)
    movl  (%rdx), %eax   <- reload    addl  %eax, (%rsi)
    addl  %eax, (%rsi)                ret
    ret
```

`arm-none-eabi-gcc -O2 -mcpu=cortex-m4` shows the same: two `ldr` from `[r2]` without `restrict`,
one with. In loops over arrays, the saved reloads are what permits vectorisation.

The promise is unchecked: calling the `restrict` version with overlapping arguments is undefined,
and no compiler or sanitizer will say so. `restrict` is therefore mostly *interface
documentation*: in `memcpy(void *restrict dst, const void *restrict src, size_t n)` those two
keywords are where "must not overlap" is written, and `memmove` has none. (C++ has only the
`__restrict` extension.)

**Strict aliasing** is a second, automatic source of the same assumption. An object may be
accessed only through an lvalue of its own type, a signed/unsigned or qualified variant, a struct
or union containing it, or a **character type** (C11 §6.5p7). Compilers turn that around: a
`float *` and a `uint32_t *` cannot legally reach the same object, so at `-O2` a store through
one is assumed not to affect a load through the other. Type punning by pointer cast,
`*(uint32_t *)&some_float`, breaks the rule and can read a stale value. The defined alternatives:
inspect bytes through `unsigned char *`, or `memcpy` between the two objects. More in
[chapter 1.07](../07-undefined-behavior-and-integer-rules/README.md).

## 10. The bug catalogue, as AddressSanitizer reports it

AddressSanitizer (ASan, `-fsanitize=address`) makes memory errors visible when they happen. The
compiler surrounds every stack, global and heap object with poisoned **red zones**, keeps freed
memory poisoned for a while, and checks every load and store; touching poisoned memory stops the
program with a report. It roughly halves speed and needs an operating system, so it runs on the
host, not on a Cortex-M: the main reason to keep parsing and protocol logic hardware-independent
and unit-test it on the host.

`make run-bugs` in `examples/` builds and runs one deliberately broken program per bug class. The
reports below are excerpts pasted from that run with gcc 13.3: long lines are cut with `...` and
C-library start-up frames are omitted. The number after `==` is the process id; it and the
addresses change on every run.

**Off-by-one write** (`bugs/bug_off_by_one.c`: `for (i = 0; i <= count; i++) out[i] = …`):

```text
==9310==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x7f0544a00040 ...
WRITE of size 4 at 0x7f0544a00040 thread T0
    #0 0x55ffd6f483b2 in fill_squares bugs/bug_off_by_one.c:14
    #1 0x55ffd6f48489 in main bugs/bug_off_by_one.c:22

Address 0x7f0544a00040 is located in stack of thread T0 at offset 64 in frame
    #0 0x55ffd6f483fb in main bugs/bug_off_by_one.c:19

  This frame has 1 object(s):
    [32, 64) 'squares' (line 20) <== Memory access at offset 64 overflows this variable
```

Read it in this order. Line 1: the class. Line 2: the access, a 4-byte write, one `int`. First
stack: where it happened. Then the object: `squares` occupies frame offsets `[32, 64)`, eight
`int`s, and the access was at offset 64, the first byte past it: an off-by-one.

**Unbounded copy** (`bugs/bug_strcpy_overflow.c`: `strcpy` of a 19-character name into `char[16]`):

```text
==9311==ERROR: AddressSanitizer: global-buffer-overflow on address 0x55af00555410 ...
WRITE of size 20 at 0x55af00555410 thread T0
    #0 0x7f3fca4a7922 in strcpy ../../../../src/libsanitizer/asan/asan_interceptors.cpp:563
    #1 0x55af005522c9 in set_name bugs/bug_strcpy_overflow.c:17
    #2 0x55af00552377 in main bugs/bug_strcpy_overflow.c:24

0x55af00555410 is located 0 bytes after global variable 'device_name' defined in 'bugs/bug_strcpy_overflow.c:12:13' (0x55af00555400) of size 16
```

Frame `#0` is the sanitizer's replacement for `strcpy`; your bug is the first frame in your own
code, `#1`. `WRITE of size 20` is 19 characters plus the terminator.

**Missing terminator** (`bugs/bug_missing_nul.c`: `strncpy` fills `char id[8]`, then `strlen(id)`):

```text
==9312==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x7f15f9d00028 ...
READ of size 9 at 0x7f15f9d00028 thread T0
    #0 0x7f15fce7d96e in strlen ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors.inc:391
    #1 0x555e20b893bb in store_id bugs/bug_missing_nul.c:16
  This frame has 1 object(s):
    [32, 40) 'id' (line 13) <== Memory access at offset 40 overflows this variable
```

A *read* overflow inside `strlen`, `printf` or `strcmp` is the signature of a string that lost its
terminator. The line reported is where the string was used; the defect is the earlier line that
built it.

**Dangling pointer.** Several variants, one cause: a pointer outlived its target.

```text
==9313==ERROR: AddressSanitizer: stack-use-after-scope on address 0x7f66e3300020 ...
READ of size 4 at 0x7f66e3300020 thread T0
    #0 0x564503e094b1 in main bugs/bug_dangling_scope.c:20
    [32, 36) 'reading' (line 16) <== Memory access at offset 32 is inside this variable
```

```text
==9315==ERROR: AddressSanitizer: heap-use-after-free on address 0x503000000040 ...
READ of size 1 at 0x503000000040 thread T0
    #0 0x558abab39364 in main bugs/bug_use_after_free.c:23
0x503000000040 is located 0 bytes inside of 32-byte region [0x503000000040,0x503000000060)
freed by thread T0 here:
    #1 0x558abab39315 in main bugs/bug_use_after_free.c:21
previously allocated by thread T0 here:
    #1 0x558abab392be in main bugs/bug_use_after_free.c:15
```

Note "is *inside* this variable": the address is right, the time is wrong. The heap report gives
three stacks (use, `free`, allocation), usually the whole diagnosis. Returning the address of a
local (`bugs/bug_dangling_return.c`) is reported as `stack-use-after-return`, a run-time option
(`ASAN_OPTIONS=detect_stack_use_after_return=1`) that is on by default in the toolchains used
here and off in older ones.

**Uninitialised pointer** (`bugs/bug_uninit_pointer.c`: `int *dest; *dest = value;`). ASan does
not track initialisation. Same source, same flags, two compilers, two outcomes:

```text
gcc 13.3:    bugs/bug_uninit_pointer.c:30:11: runtime error: store to null pointer of type 'int'
clang 18.1:  no crash this time - the write landed somewhere          [exit status 0]
```

With gcc the leftover bytes in the stack slot happened to be zero and UBSan's null check fired.
With clang they formed a valid address, and the program wrote 42 into unrelated memory and
carried on. The defence is at compile time, under `-Wall`:

```text
warning: 'dest' is used uninitialized [-Wuninitialized]                       (gcc)
warning: variable 'dest' is uninitialized when used here [-Wuninitialized]    (clang)
```

**Know the blind spots.** ASan sees an access only if it lands in a red zone. An overflow from one
struct member into the next stays inside the object: `make run-blindspot` runs
`bugs/bug_intra_object.c`, which copies five bytes into a `char tag[4]` member. With ASan alone it
prints `tag=TEMP count=0 (count was 7)` and exits 0; adding `-fsanitize=undefined` reports
`index 4 out of bounds for type 'char [4]'`. A wild index that jumps over the red zone into
another live object is also missed, as is any path your tests never run. Use warnings as errors
and both sanitizers together.

## Worked example

**Problem.** Parse configuration text made of `key = value` lines with `#` comments, as it might
arrive from a file or a serial console, and apply it to a settings struct, rejecting anything
malformed with a specific reason. The input must not be modified, may lack a terminator, and
nothing may be allocated.

**Design.** Everything rests on one type, a (pointer, length) view of text:

```c
/* examples/kvline/span.h (excerpt) */
typedef struct {
    const char *ptr;   /* first byte; not NUL-terminated */
    size_t      len;   /* number of bytes */
} span_t;
```

A span is two machine words, passed and returned by value. Because the length travels with the
pointer, sub-strings are free (`span_trim` adjusts two fields), no terminator is ever written
into the input, and every loop has an explicit bound. C++'s `std::string_view` is this struct.
Each function consumes from the front of a span:

```c
/* examples/kvline/span.c (excerpt) */
bool span_next_line(span_t *rest, span_t *line)
{
    if (rest->len == 0) {
        return false;
    }

    const char *nl       = memchr(rest->ptr, '\n', rest->len);
    size_t      line_len = (nl != NULL) ? (size_t)(nl - rest->ptr) : rest->len;
    size_t      consumed = (nl != NULL) ? line_len + 1 : line_len;

    *line = span_make(rest->ptr, line_len);
    if (line->len > 0 && line->ptr[line->len - 1] == '\r') {
        line->len--; /* CRLF line ending */
    }

    rest->ptr += consumed; /* at most one past the last byte: still a valid pointer */
    rest->len -= consumed;
    return true;
}
```

The chapter is in those lines: `memchr` is the bounded counterpart of `strchr`; `nl - rest->ptr`
is pointer subtraction within one array, non-negative by construction, so converting to `size_t`
is safe; `len > 0` guards the `len - 1` index; and `rest->ptr` can reach one-past-the-end but no
further.

Comparison with a literal checks lengths first, because `memcmp` alone would accept `baud` for
`baudrate`:

```c
/* examples/kvline/span.c (excerpt) */
size_t n = strlen(lit);
return s.len == n && (n == 0 || memcmp(s.ptr, lit, n) == 0);
```

Numbers go through `strtol`, which needs a terminated string. `span_to_long` copies the digits
into an 80-byte local buffer (longer input is `NUM_TOO_LONG`), terminates it, and checks
`end != buf + s.len` rather than `*end != '\0'`, which also rejects a span with an embedded zero
byte such as `12\0junk`.

**Testing "never reads past `len`".** The tests place every input in an array exactly as long as
the text, without terminator, so that under `make SAN=1 test` one byte of overread hits a red
zone:

```c
/* examples/kvline/test_kvline.c (excerpt) */
#define EXACT(name, text)              \
    char name[sizeof(text) - 1];       \
    memcpy(name, text, sizeof(name));  \
    span_t name##_s = span_make(name, sizeof(name))
```

The last test feeds every prefix of a document through the pipeline this way, covering input cut
off at every possible byte.

**Run.** The demo input has CRLF and LF endings, a blank line, a trailing comment and five
different errors:

```text
$ cd examples && make && build/kv_demo
line  2: set name = psu-rack-b
line  3: set baud = 115200
line  5: set addr = 0x48
line  6: rejected retries: not a number | 3x
line  7: error: no '='     | timeout
line  8: error: bad key    | 2fast   = 1
line  9: rejected baud: out of range for long | 99999999999999999999
line 10: rejected name: longer than 15 characters | a-name-that-is-far-too-long
line 11: set retries = 5
11 lines, 4 applied, 5 rejected
name="psu-rack-b" baud=115200 addr=0x48 retries=5
```

```text
$ make SAN=1 test
...
[   ok   ] kv_classifies_blank_and_malformed_lines
[   ok   ] every_prefix_of_a_document_parses_without_overreading
13 tests, 103 checks, 0 failed checks, 0 failed tests
```

**What the run taught.** The first version of `span_copy_cstr` wrote an empty string into the
destination when the text did not fit, and the demo's last line printed `name=""`: rejected line
10 had destroyed the name stored by line 2. The function now checks the fit *before* writing, and
a test asserts that a failed copy leaves the destination untouched. Validate first, then commit.

## Common mistakes

1. **`sizeof` of a parameter.**
   *Symptom:* only the first 4 or 8 bytes of a buffer are cleared, copied or checksummed.
   *Cause:* the parameter was written like an array (`uint8_t buf[64]`) but is a pointer.
   *Fix:* pass the size as a parameter; use `sizeof` only where the real array is declared.
   *Catch it earlier:* `-Wall` enables `-Wsizeof-array-argument` and `-Wsizeof-pointer-memaccess`.

2. **Trusting `strncpy` to terminate.**
   *Symptom:* a name occasionally prints with garbage after it; ASan reports a READ overflow
   inside `strlen` or `printf`.
   *Cause:* the source was at least as long as the count, so no terminator was written.
   *Fix:* `snprintf(dst, sizeof dst, "%s", src)` with its return value checked.
   *Catch it earlier:* test with a source of exactly the buffer's size; `-Wstringop-truncation`.

3. **Forgetting the terminator's byte.**
   *Symptom:* whatever follows a buffer is corrupted, only for inputs of maximal length.
   *Cause:* storage sized `strlen(s)` instead of `strlen(s) + 1`, or a loop bounded by `<=`.
   *Fix:* declare sizes as "characters + 1": `char name[NAME_MAX_CHARS + 1]`.
   *Catch it earlier:* unit tests at exact fit and at one over, run under ASan.

4. **Keeping a pointer to a dead object.**
   *Symptom:* a correct value turns to garbage after an unrelated function call.
   *Cause:* a function returned or stored the address of a local, or a pointer was kept after
   `free`.
   *Fix:* let the caller supply the storage (`buffer, size`).
   *Catch it earlier:* `-Wreturn-local-addr` (gcc), `-Wreturn-stack-address` (clang); ASan for
   the indirect cases.

5. **Comparing strings with `==`.**
   *Symptom:* `if (cmd == "on")` is never true although the text matches.
   *Cause:* both operands decay to pointers; addresses are compared.
   *Fix:* `strcmp(a, b) == 0`, or length plus `memcmp` for unterminated text.
   *Catch it earlier:* gcc `-Waddress` ("comparison with string literal results in unspecified
   behavior"), clang `-Wstring-compare`; both in `-Wall`.

6. **Unchecked number conversion.**
   *Symptom:* a mistyped setting silently becomes 0, or `"115200x"` is accepted.
   *Cause:* `atoi`, or `strtol` without checking `end`, `errno` and the range.
   *Fix:* one wrapper performing every check of the section 8 flowchart, used everywhere.
   *Catch it earlier:* tests for empty input, trailing junk, a lone sign and an over-long digit
   string.

7. **`memcpy` within one buffer, or a cast instead of a copy.**
   *Symptom:* shifting data in a buffer corrupts it on one platform only; a packet parser works on
   the PC and faults on a small microcontroller.
   *Cause:* overlapping ranges given to `memcpy`; a byte buffer cast to a wider pointer type.
   *Fix:* `memmove` for the first; `memcpy` into a typed object for the second.
   *Catch it earlier:* gcc `-Wrestrict` and ASan's `memcpy-param-overlap`; UBSan's alignment
   check and `-Wcast-align`.

## In industry

- **The Linux kernel** documents its retreat from the classic functions in *Deprecated
  Interfaces, Language Features, Attributes, and Conventions*: `strcpy`, `strncpy` on terminated
  strings and `strlcpy` give way to `strscpy`, which always terminates and reports truncation.
  Its `ARRAY_SIZE` macro checks at compile time that the argument is a real array.
- **Coding standards** turn this chapter into rules. MISRA C:2012 requires pointer arithmetic to
  stay within one array (Rule 18.1), advises indexing over `+`/`-` on pointers (Rule 18.4),
  restricts casts between pointers to different object types (Rule 11.3) and bans the `atoi`
  family (Rule 21.7). SEI CERT C covers the same ground as ARR30-C, STR31-C, STR32-C and ERR34-C.
  See chapter [1.12](../12-defensive-c-and-coding-standards/README.md).
- **Security history** is largely this chapter. The 1988 Morris worm overflowed a buffer through
  `gets` in `fingerd`. Heartbleed (CVE-2014-0160) was a `memcpy` whose length came from the
  attacker's packet and was never compared with the data actually received.
- **Sanitizers and fuzzing** are routine: large projects test under ASan continuously (the
  kernel has its own, KASAN), and parsers are fuzzed with libFuzzer or AFL++ built with ASan.
- **Firmware teams** cannot run ASan on the target, so they keep parsers and protocol code
  hardware-independent, test them on the host with sanitizers, and add static analysis
  (`cppcheck`, `clang-tidy`, gcc `-fanalyzer`). See
  [4.23 — Firmware testing](../../04-embedded-systems/23-firmware-testing/README.md).

## Reading the documentation

**The C standard.** The authoritative text is ISO/IEC 9899:2011; the free final draft **N1570**
is what engineers actually read. Three things make it navigable:

- *Structure.* Clause 6 is the language, clause 7 the library, Annex J the portability summary.
  Annex J.2 lists every undefined behaviour with a back-reference to its clause; searching it for
  "pointer" is the fastest way to find a rule.
- *Constraints versus Semantics.* Each language subclause has both. Violating a **constraint**
  obliges the compiler to diagnose. Violating a "shall" anywhere else is undefined behaviour with
  no diagnostic required (§4p2). The pointer-arithmetic rule sits under *Semantics*, which is why
  no compiler has to warn about it.
- *Citations* give clause and paragraph: §6.5.6p8 is paragraph 8 of "Additive operators".

Where this chapter's rules are written: decay §6.3.2.1p3; pointer conversions, null and alignment
§6.3.2.3; subscripting §6.5.2.1; pointer arithmetic §6.5.6p8–9; comparison §6.5.8p5; aliasing
§6.5p7; `restrict` §6.7.3.1; array parameters §6.7.6.3p7; string literals §6.4.5; `argv`
§5.1.2.2.1; `snprintf` §7.21.6.5; `strtol` §7.22.1.4; `<string.h>` §7.24. A first reading
exercise: open §7.24.2.4 (`strncpy`), read its description and footnote, and confirm both
behaviours shown in section 8.

**Manual pages.** `man 3 strtol`, `man 3 snprintf`, and so on. Read SYNOPSIS (look for `restrict`
and `const`), RETURN VALUE, then BUGS / CAVEATS / NOTES, where the hazards are admitted. The
Linux `strtol` page contains a complete example with the error checks. STANDARDS (older pages:
CONFORMING TO) says whether a function is ISO C, POSIX or an extension: `strnlen` is POSIX,
`strlcpy` is BSD. macOS ships the BSD pages.

**cppreference.** Its C section is a reliable paraphrase of the standard; watch the "(since C99)"
and "(until C11)" markers.

**Compiler and sanitizer manuals.** To learn what a warning means, search the GCC manual's
"Warning Options" for the flag printed in brackets after the diagnostic. `-fsanitize=` is under
"Instrumentation Options" (GCC) and on Clang's AddressSanitizer and UndefinedBehaviorSanitizer
pages. Run-time options are listed by the program itself: `ASAN_OPTIONS=help=1 ./your_program`.

## Practical lab

In [lab.md](lab.md) you implement `strkit`, four primitives a command console needs: a bounded
copy that reports truncation, an overflow-checked parser for unterminated text, an exact-match
table lookup, and an in-place `argv` splitter with quoting. The header in `lab/` is the
specification; `make test` runs 29 tests that fail on the skeleton and must pass under both
sanitizers. Budget two to three hours.

## Exercises

Twelve exercises, from tracing expressions by hand to designing a string-builder API, are in
[exercises.md](exercises.md). Worked solutions are kept separately in the `solutions/` directory
(`solutions/solutions.md` plus compiled source files); attempt each exercise before opening it.

## Knowledge check

[quiz.yaml](quiz.yaml) has 14 questions. Run it with `eng quiz tb-1-02-pointers-arrays-strings`.
The spaced-repetition deck is [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers are in [interview.yaml](interview.yaml). Answer each aloud before reading them.

1. What is the difference between `char s[] = "hello";` and `char *s = "hello";`?
2. Inside `void f(int a[10])`, what is `sizeof(a)`, and why? How should the function be written?
3. Explain `const char *p`, `char *const p` and `const char *const p`.
4. Implement `memmove`. Why can it not simply call `memcpy`?
5. What is wrong with `strncpy(dst, src, sizeof dst)`, and what do you use instead?
6. Convert a string to an integer robustly. Which failure modes must be detected?
7. Given `int a[3][4]`, what are the types of `a`, `a[0]`, `&a` and `a + 1`? Why can it not be
   passed to a function taking `int **`?
8. What does `restrict` mean, and what happens if a caller violates it?
9. A device name is sometimes followed by garbage characters. How do you find the cause?

## Summary

- An object is bytes with a size, type, address, alignment and lifetime. A pointer is an address
  plus a compile-time type; it carries no length and no validity information.
- `p + n` advances by `n * sizeof(*p)` bytes and is defined only within one array or one past its
  end. `a[i]` is `*(a + i)`. Pointer differences are `ptrdiff_t`, in elements.
- An array decays to a pointer to its first element except under `sizeof`, under `&`, and as a
  string-literal initialiser. Array parameters are pointers, so pass lengths explicitly.
- `arr` and `&arr` share an address and differ in type. A 2-D array is one contiguous row-major
  object, not an `int **`.
- Read declarations from the name outward; put `const` on everything you only read.
- `void *` erases the type; converting back, alignment included, is your job. Read typed values
  out of byte buffers with `memcpy`.
- A string is bytes up to the first NUL. Carry lengths, check `snprintf`'s return value, check
  `end`, `errno` and range after `strtol`, never trust `strncpy` to terminate, and use `memmove`
  for overlap.
- `restrict` is an unchecked promise of no aliasing; strict aliasing is the compiler assuming the
  same of pointers to different types.
- AddressSanitizer names the bug class, the access and the object, but misses uninitialised
  pointers and overflows inside one object; warnings and UBSan cover part of that gap.

## References

- ISO/IEC 9899:2011, *Programming languages — C* (C11). Final draft N1570:
  <https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf>. Sections as cited above.
- *Rationale for International Standard — Programming Languages — C*, Revision 5.10 (the C99
  Rationale), discussion of `strncpy`:
  <https://www.open-std.org/jtc1/sc22/wg14/www/C99RationaleV5.10.pdf>.
- Kernighan & Ritchie, *The C Programming Language*, 2nd ed., chapter 5 "Pointers and Arrays".
- Bryant & O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed., chapter 3, the
  sections on array allocation and access and on buffer overflow.
- cppreference, C reference: <https://en.cppreference.com/w/c/language/array>,
  <https://en.cppreference.com/w/c/language/restrict>,
  <https://en.cppreference.com/w/c/string/byte/strncpy>,
  <https://en.cppreference.com/w/c/string/byte/strtol>.
- Linux man-pages, strtol(3): <https://man7.org/linux/man-pages/man3/strtol.3.html>; snprintf(3),
  strncpy(3) and memmove(3) in the same collection.
- GCC manual, "Options to Request or Suppress Warnings" and "Program Instrumentation Options":
  <https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html>,
  <https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html>.
- Clang documentation: <https://clang.llvm.org/docs/AddressSanitizer.html>,
  <https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html>.
- Linux kernel documentation, "Deprecated Interfaces, Language Features, Attributes, and
  Conventions": <https://docs.kernel.org/process/deprecated.html>.
- MISRA C:2012, *Guidelines for the use of the C language in critical systems*, and the SEI CERT
  C Coding Standard. Cited by title; the rule numbers in "In industry" are from memory and were
  not checked against a copy (unverified).
- Arm, *Armv7-M Architecture Reference Manual* and *Armv6-M Architecture Reference Manual*,
  alignment support; `SCB_CCR_UNALIGN_TRP` is defined in the vendored
  `third_party/cmsis/core/core_cm4.h`. Fault behaviour not hardware-tested here (unverified).
