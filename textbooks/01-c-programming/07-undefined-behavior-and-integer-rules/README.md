---
id: tb-1-07-undefined-behavior-and-integer-rules
title: Undefined behavior and the integer rules
type: chapter
domain: c
tags: [c, undefined-behavior, integer-conversions, overflow, strict-aliasing, sanitizers, security]
difficulty: 3
status: draft
prerequisites:
  - tb-1-01-c-foundations-and-build-process
  - tb-1-02-pointers-arrays-strings
  - tb-1-04-dynamic-memory-management
  - tb-1-06-bit-manipulation
next: [tb-1-08-preprocessor-linkage-and-qualifiers]
verified: "examples, lab (skeleton fails, reference passes) and exercise solutions built and run with gcc 13.3.0 and clang 18.1.3 on Linux x86-64, including ASan+UBSan; Cortex-M4 assembly inspected with arm-none-eabi-gcc 13.2 but not executed; not built on macOS or arm64; not hardware-tested"
updated: 2026-12-22
---

# 1.07 — Undefined behavior and the integer rules

> **Why this matters**
> C compilers optimize on the assumption that your program never does certain things, and integer arithmetic is where ordinary-looking code does them most often. A length field that goes negative, a timeout that fails after 49 days, a safety check that exists in the source and not in the binary: each comes from a rule in this chapter. Firmware has no operating system to contain the damage, and parsers that face a network or a serial line are where these mistakes become security holes.

## Learning objectives

After this chapter you can:

- classify a construct as undefined, unspecified, implementation-defined or locale-specific, and say what each category lets the compiler do;
- explain the as-if rule and predict which facts an optimizer may deduce from a piece of code;
- derive the type and value of any integer expression by applying promotion, then the usual arithmetic conversions, then conversion on assignment;
- distinguish unsigned wraparound from signed overflow and use wraparound correctly for timers and ring counters;
- state the effective type rule and reinterpret bytes without violating it;
- identify unsequenced modifications and code that depends on an unspecified evaluation order;
- write bounds checks and size computations that cannot overflow;
- read UndefinedBehaviorSanitizer and AddressSanitizer reports, and say what each tool cannot see.

## Prerequisites and where this leads

You need to compile and run C from the command line ([C foundations and the build process](../01-c-foundations-and-build-process/README.md)), understand pointers and arrays ([Pointers, arrays and strings](../02-pointers-arrays-strings/README.md)) and `malloc` ([Dynamic memory management](../04-dynamic-memory-management/README.md)), and be at ease with binary, two's complement and shifts ([Bit manipulation](../06-bit-manipulation/README.md)).

Next is [The preprocessor, linkage and qualifiers](../08-preprocessor-linkage-and-qualifiers/README.md), where `volatile` and `const` get their full treatment. [Defensive C, static analysis and coding standards](../12-defensive-c-and-coding-standards/README.md) turns the habits here into project rules. [Compiler internals](../../03-machine-level/06-compiler-internals/README.md) shows how optimizers represent the facts they deduce, and [Firmware security](../../04-embedded-systems/26-firmware-security/README.md) picks up the attack side.

## 1. The contract between your program and the compiler

### 1.1 The abstract machine

The C standard does not describe what your processor does. It describes an **abstract machine**: an idealized computer that evaluates your program one operation at a time. A conforming implementation must produce a real program whose *observable behaviour* matches what that abstract machine would have done. Observable behaviour means, essentially, accesses to `volatile` objects, data written to files, and the interaction with interactive devices (C11 §5.1.2.3).

Everything else is free. The compiler may reorder, merge, delete or invent internal computations as long as an observer cannot tell. This is the **as-if rule**. It is why a local variable may never exist in memory, why a loop that sums a constant range may become a single `mov`, and why a `printf` you add to investigate a bug can change the bug.

For some programs the abstract machine has no defined step. The standard then places **no requirement** on the real program, and that is what turns a small mistake into an arbitrarily strange result.

### 1.2 Four kinds of "the standard does not say exactly"

| Category | Who decides | Must it be documented? | Examples |
|---|---|---|---|
| **Implementation-defined** | the implementation, consistently | yes | whether `char` is signed; `>>` of a negative value; converting 200 to `int8_t`; `sizeof(int)` |
| **Unspecified** | the implementation, from a set the standard allows, possibly differently each time | no | order in which function arguments are evaluated; the value of padding bytes |
| **Undefined** | nobody: no requirements at all | no | signed overflow; out-of-bounds access; dereferencing a null or dangling pointer; data races |
| **Locale-specific** | the current locale | yes | whether `isupper` accepts letters outside `A`–`Z` |

The definitions are C11 §3.4, and Annex J collects the instances of each.

The practical difference is large. Code that depends on **implementation-defined** behaviour is not portable, but it is predictable: read your compiler manual, write the assumption down, and ideally assert it with `_Static_assert`. Code that depends on **unspecified** behaviour is correct only if every permitted choice gives an acceptable result. Code with **undefined behaviour** (UB) is wrong even when its output today is the one you wanted, because nothing obliges tomorrow's compiler, optimization level or surrounding code to preserve it.

`examples/eval_order.c` shows unspecified behaviour. Each output is legal:

```text
gcc 13.3:    arguments evaluated:      third second first | n = 123
clang 18.1:  arguments evaluated:      first second third | n = 123
```

The parameters receive the right values in both runs; only the order of the side effects differs. If `first`, `second` and `third` had each popped a byte from a receive queue, one of those builds would assemble the message backwards.

### 1.3 Why leave behaviour undefined?

Three reasons, and you need all three to stop thinking of UB as an oversight.

**Hardware differs.** A shift by 32 on a 32-bit register gives different results on different processors: x86 uses only the low five bits of the count, while an Arm Cortex-M register shift looks at the low byte and yields zero for counts of 32 or more. Integer division by zero raises an exception on x86; on a Cortex-M3 or M4 it returns zero unless a trap bit is set. Defining one result would force some targets to emit extra instructions on every shift and division.

**Checking costs something.** Defining out-of-bounds access as "traps" would require every pointer to carry its bounds. C chose to trust the programmer.

**Optimization needs facts.** If signed overflow cannot occur in a correct program, then `i + 1 > i` is always true, a loop counting `for (i = 0; i <= n; i++)` terminates, and a 32-bit index can be kept in a 64-bit register without re-truncating it on every iteration.

The third reason is the one that surprises people. The compiler does not search your program for mistakes and punish them. It reasons forward from the premise that the program is correct:

```mermaid
flowchart TD
    A["Source contains an operation<br/>that is undefined for some values"] --> B["Premise: this execution<br/>never uses those values"]
    B --> C["Deduce a fact<br/>(p is not null, x + 1 does not wrap, i &lt; 4)"]
    C --> D["Propagate the fact<br/>before and after the operation"]
    D --> E["Delete branches and checks<br/>the fact makes redundant"]
    E --> F["Binary no longer contains<br/>the check you wrote"]
```

Note "before and after". UB is a property of an entire execution, not of the moment the bad instruction runs. If an execution is going to perform an undefined operation, the standard places no requirement even on what happened earlier in it, so effects can appear to travel backwards in time: a log message before the bad line may vanish with the branch that contained it.

One related rule bites embedded programmers. C11 §6.8.5 lets the compiler assume that a loop whose condition is not a constant expression, and which performs no I/O, `volatile` access, synchronization or atomic operation, eventually terminates. A wait loop on an ordinary flag set by an interrupt is therefore not guaranteed to wait; see [chapter 8](../08-preprocessor-linkage-and-qualifiers/README.md) on `volatile`.

## 2. What an optimizer does with undefined behaviour

The files `examples/ub_*.c` each isolate one kind of UB. They are excluded from the normal build. `make ub` compiles each at `-O0` and `-O2` and runs it; `make CC=clang ub` repeats with Clang. These are the results from gcc 13.3.0 and clang 18.1.3 on x86-64:

| Expression under test | gcc -O0 | gcc -O2 | clang -O0 | clang -O2 |
|---|---|---|---|---|
| `next_is_bigger(INT_MAX)` | 1 | 1 | 0 | 1 |
| `iterations(INT_MAX - 1)` | 0 | 1 | 0 | 3 |
| `device_check(NULL)` | segfault | 0 | segfault | -1 |
| `gain_for(0)` (uninitialized) | 0 | 42 | 0 | 42 |
| `is_known(12345)` (out of bounds) | 0 | 1 | 0 | 0 |
| value returned after aliasing write | 0 | 1 | 0 | 1 |
| `1u << 32`, count visible to compiler | 1 | 0 | 1 | garbage |
| `1u << 32`, count hidden | 1 | 1 | 1 | 1 |

Do not memorise the table. **Your results may differ**, and every entry is permitted. What it teaches is that neither "the optimization level" nor "the compiler" has a fixed meaning for a program with UB.

### 2.1 Signed overflow is assumed impossible

```c
/* examples/ub_signed_overflow.c */
__attribute__((noinline)) int next_is_bigger(int x)
{
    return x + 1 > x;
}
```

At `-O2` both compilers reduce the whole function to "return 1":

```text
next_is_bigger:            # gcc -O2 and clang -O2, x86-64
        mov     eax, 1
        ret
```

No addition remains. GCC performs this particular fold even at `-O0`, which is why that column reads 1: "no optimization" is not "literal translation".

The consequence for real code is that **an overflow check written after the fact does not work**:

```c
int add_sat100(int a)
{
    if (a + 100 < a) return INT_MAX;   /* "did it wrap?" */
    return a + 100;
}
```

Both compilers at `-O2` emit `lea eax, [rdi+100]` and `ret`. The check is gone, because in a defined execution `a + 100` is never less than `a`.

Loops are affected too. The second function in the same file is meant to run three times:

```c
/* examples/ub_signed_overflow.c */
    for (int i = start; i < start + 3; i++) {
        count++;
        if (count > 10) {
            break; /* safety net so that no build can spin forever */
        }
    }
```

With `start = INT_MAX - 1` the mathematical bound does not fit in an `int`. At `-O0` the bound wraps to a large negative number and the body never runs. Clang `-O2` computes the trip count algebraically, `(start + 3) - start = 3`, and replaces the loop with `mov eax, 3`. GCC `-O2` rewrites the test as `i <= start + 2`, computes that bound with a wrapping instruction, and leaves after one iteration. Three answers from one source file.

### 2.2 A dereference proves a pointer is not null

```c
/* examples/ub_null_check.c */
    int flags = p->flags; /* BUG: dereference first ... */
    (void)flags;
    if (p == NULL) {      /* ... test second */
        return -1;
    }
    return 0;
```

GCC `-O2` emits `xor eax, eax; ret`: it used the dereference to conclude `p != NULL`, deleted the test, and then deleted the unused load as well. The function now returns success for a null pointer. The Arm build does the same (`movs r0, #0; bx lr`), and on a microcontroller, where address 0 is usually readable flash, there would not even be a fault to warn you.

Clang gives -1 here only because it discarded the unused load *before* drawing any conclusion from it. Change the function to return `flags` and both compilers remove the test, leaving a bare load. This has happened in production: CVE-2009-1897 was a Linux `tun` driver that read a field through a pointer and then tested the pointer; GCC removed the test, which made the bug exploitable. The kernel has since been built with `-fno-delete-null-pointer-checks`. With that flag, the demo above returns -1 again.

### 2.3 An uninitialized variable has no value you may rely on

```c
/* examples/ub_uninit.c */
    int gain;
    if (calibrated) {
        gain = 42;
    }
    return gain;
```

At `-O2` both compilers return 42 for `calibrated == 0`. The path on which `gain` is never assigned would be undefined, so the only value the function can legitimately return is 42, and the branch is deleted. At `-O0` the run printed 0, which is the dangerous outcome: it looks initialized. Under `-fsanitize=undefined` the same source printed 1819242352.

Precisely: reading an uninitialized automatic variable whose address is never taken is undefined (C11 §6.3.2.1). Other uninitialized reads, such as a byte of fresh `malloc` memory, yield an *indeterminate value*, which you must treat as equally unusable.

### 2.4 Out-of-bounds access

```c
/* examples/ub_out_of_bounds.c */
    for (int i = 0; i <= 4; i++) { /* BUG: should be i < 4 */
        if (table[i] == v) {
            return 1;
        }
    }
    return 0;
```

`table` has four elements. GCC `-O2` compiles the whole function to `mov eax, 1; ret`. The reasoning: if no element among the first four matches, the program reads `table[4]`, which is undefined; therefore one of the first four must match; therefore the answer is 1. Clang `-O2` instead vectorizes the four legal comparisons and then really reads the fifth word. Both are conforming.

The more familiar outcome of an out-of-bounds *write* is corruption of a neighbouring object, which [chapter 3](../03-memory-model-stack-heap-static/README.md) and [chapter 4](../04-dynamic-memory-management/README.md) cover.

### 2.5 Shifts

For `E1 << E2` and `E1 >> E2` (C11 §6.5.7) the result has the type of the *promoted left operand*, and:

- a negative count, or a count greater than or equal to the width of that type, is undefined;
- left-shifting a negative value is undefined;
- left-shifting a nonnegative signed value so that the mathematical result does not fit is undefined (`1 << 31` with 32-bit `int`);
- right-shifting a negative value is implementation-defined.

`examples/ub_shift.c` evaluates `1u << 32` twice. Where the count is hidden at run time, x86 masked it to 0 and returned 1. Where the compiler could see it, GCC folded the expression to 0 and Clang printed 3118032536 in one run and 1998023928 in another: whatever was left in the register used for that `printf` argument. The same file behaves differently again on Cortex-M, where `lsls r0, r0, r1` produces 0 for a count of 32.

Always write `UINT32_C(1) << n` or `1u << n`, and ensure `n < 32` before shifting. GCC documents that it does not exploit the latitude on signed `<<` of the last two cases, but `-fsanitize=shift` still reports them, and another compiler need not be so generous.

### 2.6 Unsequenced modification

```c
/* examples/ub_unsequenced.c */
    int i = 5;
    i = i++ + 1; /* BUG */
```

All four builds printed 6, and the code is still undefined. Section 6 explains the rule. This is the important case where testing shows nothing and only the warning (`-Wsequence-point` in GCC, `-Wunsequenced` in Clang) or a reader who knows the rule will find it.

### 2.7 Other undefined behaviour you will meet

Annex J.2 lists about two hundred cases. The ones that matter most in systems code: using an object after its lifetime ended (returning the address of a local, use after `free`); freeing a pointer twice; creating a pointer outside its array other than one past the end; converting to a pointer type for which the address is misaligned; modifying a string literal or an object defined `const`; dividing by zero, and also `INT_MIN / -1` or `INT_MIN % -1`, whose quotient does not fit (on x86 both kill the process with `SIGFPE`); converting a floating-point value to an integer type that cannot hold its integral part; and data races between threads.

## 3. The integer rules

Every integer expression is evaluated by a fixed pipeline. Learn the pipeline and nothing in this section needs memorising as a special case.

```mermaid
flowchart LR
    A["operands as declared"] --> B["1. integer promotions<br/>(narrow types become int)"]
    B --> C["2. usual arithmetic conversions<br/>(find one common type)"]
    C --> D["3. operate in that type<br/>(signed overflow is UB,<br/>unsigned wraps)"]
    D --> E["4. convert to the<br/>destination type"]
```

The destination type plays **no part** in steps 1 to 3. That single fact explains a large share of integer bugs.

### 3.1 Widths are a property of the target

The standard guarantees only minimum ranges: `char` at least 8 bits, `short` and `int` at least 16, `long` at least 32, `long long` at least 64.

| Data model | `int` | `long` | `size_t`, pointers | Where you meet it |
|---|---|---|---|---|
| 16-bit `int` | 16 | 32 | 16 | Arduino Uno (AVR) |
| ILP32 | 32 | 32 | 32 | Cortex-M, ESP32 |
| LP64 | 32 | 64 | 64 | 64-bit Linux and macOS |

`arm-none-eabi-gcc -dM -E` for Cortex-M4 reports `__SIZEOF_INT__ 4`, `__SIZEOF_LONG__ 4`, `__SIZEOF_SIZE_T__ 4` and also `__CHAR_UNSIGNED__ 1`: **plain `char` is unsigned on Arm** and signed on x86 (Apple's arm64 ABI also makes it signed, so the Arm rule is not universal even on Arm). The test `if (c < 0)` compiles to "always false" for Cortex-M. Use `uint8_t` or `unsigned char` for bytes, `char` for text only.

Use the `<stdint.h>` types when width matters (`uint32_t` for a register, `int16_t` for a sample) and `size_t` for sizes and indices.

### 3.2 Integer conversion rank

Each integer type has a **rank** (C11 §6.3.1.1): `_Bool` < `char`, `signed char`, `unsigned char` < `short` < `int` < `long` < `long long`. An unsigned type has the same rank as its signed partner. Rank is not width: on LP64, `long` and `long long` are both 64 bits and still differ in rank, and on ILP32 `int` and `long` are both 32 bits and differ in rank.

### 3.3 Integer promotions

Wherever an expression may use an `int`, a value of a type with rank below `int` (and certain bit-fields) is first converted: to `int` if `int` can represent every value of the original type, otherwise to `unsigned int` (C11 §6.3.1.1). This applies to the operands of arithmetic, bitwise, shift and comparison operators, unary `+ - ~`, and arguments passed to variadic functions such as `printf`.

With a 32-bit `int`, `uint8_t`, `int8_t`, `uint16_t` and `int16_t` all become **signed** `int`. With a 16-bit `int`, `uint16_t` cannot fit, so it becomes `unsigned int`. The same line of code changes meaning between an Uno and an STM32.

`examples/integer_rules.c` asks the compiler for the result types with `_Generic`:

```text
  a + b                  -> int          (uint8_t + uint8_t)
  h * h                  -> int          (uint16_t * uint16_t)
  ~a                     -> int          (~uint8_t)
```

and prints the values that follow:

```text
  a + b            = 300                 (a = 200, b = 100)
  (uint8_t)(a + b) = 44
  ~a               = -201 (0xFFFFFF37)
  (uint8_t)~a      = 55
```

Two traps come straight out of this.

**`~` on a byte sets the upper bits.** If `mask` is `uint8_t` with value `0xF0`, then `~mask` is the `int` `0xFFFFFF0F`, and `~mask == 0x0F` is false. Write `(uint8_t)~mask == 0x0F`.

**`uint16_t * uint16_t` can overflow a signed `int`.** The largest product is $65535^2 = 4\,294\,836\,225$, while `INT_MAX` is $2\,147\,483\,647$. Code in which every declared type is unsigned therefore contains signed-overflow UB. UBSan says so plainly (from a small test program doing that multiplication):

```text
p.c:3:72: runtime error: signed integer overflow: 65535 * 65535 cannot be represented in type 'int'
```

The fix is to convert one operand before multiplying: `(uint32_t)a * b`.

### 3.4 The usual arithmetic conversions

After promotion, a binary operator needs one common type (C11 §6.3.1.8). For integers:

```mermaid
flowchart TD
    S["Both operands promoted"] --> Q1{"Same type?"}
    Q1 -- yes --> R1["Use it"]
    Q1 -- no --> Q2{"Both signed or<br/>both unsigned?"}
    Q2 -- yes --> R2["Use the higher rank"]
    Q2 -- no --> Q3{"Unsigned operand's rank<br/>&ge; signed operand's rank?"}
    Q3 -- yes --> R3["Use the UNSIGNED type"]
    Q3 -- no --> Q4{"Can the signed type hold<br/>every value of the unsigned type?"}
    Q4 -- yes --> R4["Use the signed type"]
    Q4 -- no --> R5["Use the unsigned version<br/>of the signed type"]
```

Worked through: `int + unsigned` gives `unsigned` (equal rank). `long + unsigned` gives `long` on LP64, where `long` can hold all `unsigned` values, but `unsigned long` on ILP32, where it cannot. So the value of `-1L < 1u` is **1 on your laptop and 0 on a Cortex-M**.

Shifts are the exception: each operand is promoted on its own and the result takes the left operand's type.

Constants have types too. An unsuffixed *decimal* constant takes the first of `int`, `long`, `long long` that fits; a hexadecimal one may also become unsigned at each step. With 32-bit `int`, `0xFFFFFFFF` is an `unsigned int`, while `2147483648` is a `long` or `long long`. That is why `<limits.h>` can define `INT_MIN` as `(-2147483647 - 1)` and not as `-2147483648`.

### 3.5 Conversion to the destination type

Assignment, initialization, argument passing to a prototyped function, `return` and casts convert the value (C11 §6.3.1.3):

- if the new type can represent the value, it is unchanged;
- otherwise, if the new type is **unsigned**, the result is the value reduced modulo $2^N$, where $N$ is the width: defined and portable;
- otherwise (new type **signed**), the result is **implementation-defined**, or an implementation-defined signal is raised.

For unsigned destinations, $r \equiv x \pmod{2^N}$ with $0 \le r < 2^N$. So $-1$ becomes $2^{32}-1 = 4\,294\,967\,295$, and $70\,000$ stored into a `uint16_t` becomes $70\,000 - 65\,536 = 4\,464$.

For signed destinations, GCC and Clang also reduce modulo $2^N$ into the signed range (GCC documents this), so `(int8_t)200` is $200 - 256 = -56$. That is predictable on these compilers, not promised by C.

Floating to integer is stricter: the fraction is discarded, and if the integral part does not fit, the behaviour is **undefined**. Range-check a sensor reading before casting a `float` to `int16_t`. This is not hypothetical as a class of failure: the first Ariane 5 flight was lost after an unprotected conversion of a 64-bit floating value to a 16-bit integer raised an exception (in Ada, not C).

### 3.6 The signed/unsigned comparison trap

```c
int temperature = -5;
unsigned limit = 100;
if (temperature > limit) { /* taken */ }
```

The usual arithmetic conversions turn `temperature` into `4294967291`. The comparison is well defined and wrong. `sizeof` yields `size_t`, so `if (-1 < sizeof x)` is also false.

`-Wsign-compare` (part of `-Wextra` for C) catches the direct form. The remedy is to handle the sign explicitly, not to cast until the warning stops:

```c
if (temperature >= 0 && (unsigned)temperature > limit)
```

`(int)limit` would silence the warning and break for limits above `INT_MAX`.

### 3.7 `size_t` underflow

`size_t` is unsigned, so "one less than zero" is the largest possible size.

```c
for (size_t i = n - 1; i >= 0; i--)      /* never ends: i >= 0 is always true */
for (size_t i = 0; i < len - 4; i++)     /* len < 4 gives about 2^64 iterations */
if (capacity - used > 0)                 /* true even when used > capacity */
```

The idiomatic forms never compute a negative intermediate:

```c
for (size_t i = n; i-- > 0; )            /* visits n-1 ... 0, safe for n == 0 */
for (size_t i = 0; i + 4 < len; i++)     /* add on the small side, if i + 4 cannot wrap */
if (used < capacity)                     /* compare before subtracting */
```

`examples/bug_conversions.c` computes `capacity - used` with `capacity = 6` and `used = 8` and reports room for `18446744073709551614` bytes.

### 3.8 Widen before the operation, not after

```c
uint32_t hz = 180000000u, ms = 1000u;
uint64_t wrong = (uint64_t)(hz * ms) / 1000;  /* 3906340   */
uint64_t right = (uint64_t)hz * ms / 1000;    /* 180000000 */
```

`hz * ms` is evaluated in 32-bit unsigned arithmetic, wraps, and only then is widened. Casting the *result* is too late; cast an *operand*. The same applies to `uint64_t us = seconds * 1000000u;`, and neither compiler warned about it under `-Wall -Wextra -Wconversion`, because no conversion loses anything: the loss already happened.

## 4. Wraparound is defined; overflow is not

Unsigned arithmetic is arithmetic modulo $2^N$; a computation on unsigned operands cannot overflow (C11 §6.2.5). Signed arithmetic whose result does not fit is undefined (§6.5). C23 requires two's complement representation for signed integers, and this changes neither rule: overflow is still undefined.

Note the qualification "unsigned *operands*". After promotion, `uint8_t` and `uint16_t` operands are not unsigned on a 32-bit target.

### 4.1 Using wraparound

**Elapsed time.** A millisecond tick in a `uint32_t` wraps after $2^{32}$ ms $\approx 49.7$ days. Compare *durations*, never absolute times:

```c
uint32_t elapsed = now - start;          /* correct across the wrap */
if (elapsed >= timeout) { /* expired */ }
```

Worked numbers: `start = 0xFFFFFFF0`, `now = 0x00000010`. Modulo $2^{32}$, $16 - (2^{32} - 16) = 32$ ticks, which is right. The tempting `now >= start + timeout` computes an absolute deadline; with `start` near the top, `start + timeout` wraps to a small number and the test fires immediately. The subtraction is valid as long as the true elapsed time is below $2^{32}$ ticks. With a narrower counter, cast the difference back: `(uint16_t)(now - start)`, because the subtraction itself happens in `int`.

```text
tick:   ...FFEE  FFF0 ........ FFFF 0000 ........ 0010
                  ^start                           ^now
                  |<------ now - start = 0x20 ---->|
```

**Free-running ring indices.** If `head` counts bytes written and `tail` bytes read, `head - tail` is the fill level even after both wrap, provided the capacity fits the counter type.

**Checksums, hashes, random generators** rely on modular arithmetic by design.

### 4.2 Abusing wraparound

Defined is not the same as intended. `count * size`, `offset + length` and `len + header` wrap silently, produce a small number, and pass a bounds check. No sanitizer flags this by default, because nothing illegal happened in the arithmetic; the illegal access comes later. Section 9 follows that chain.

### 4.3 Making signed overflow behave differently

- `-fwrapv` defines signed overflow to wrap. The optimizer loses the "cannot happen" premise; every row of our overflow demo then reports 0.
- `-fno-strict-overflow` has a similar effect in GCC and is what the Linux kernel uses.
- `-ftrapv` aborts on signed overflow in `+`, `-` and `*`. A test program adding 1 to `INT_MAX` died with `SIGABRT` when built by GCC and `SIGILL` by Clang. It does not cover everything (conversions, shifts), so prefer `-fsanitize=signed-integer-overflow` for testing.

These are dialect switches. Code that needs them is not portable C, so use them as a safety net over correct code, not as the fix.

## 5. Effective type and strict aliasing

### 5.1 The rule

Every object has an **effective type**: for a declared variable, its declared type; for allocated memory, the type of the lvalue last used to store into it (C11 §6.5, paragraphs 6 and 7). You may access an object only through an lvalue of:

- a compatible type, possibly qualified (`const int` for an `int`);
- the signed or unsigned version of that type;
- an aggregate or union type containing one of the above;
- a **character type**.

Anything else is undefined. The rule exists so that the compiler can know, without seeing the callers, that writing through a `float *` cannot change an `int`:

```c
/* examples/ub_strict_alias.c */
    *count = 1;
    *scale = 0.0f;
    return *count; /* may be reused from the first store */
```

Both compilers at `-O2` store 1, store 0.0, and return the constant 1. If the two pointers designate the same object, the true final value is 0:

```text
   int object                  store_both(&object, (float *)&object)
  +-------------+      1. *count = 1      -> bytes: 01 00 00 00
  | 4 bytes     |      2. *scale = 0.0f   -> bytes: 00 00 00 00
  +-------------+      3. return *count   -> -O0 reloads: 0
                                             -O2 assumes unchanged: 1
```

Where this happens in firmware and network code:

```c
uint32_t value = *(uint32_t *)&rx_buffer[offset];   /* two defects */
```

It reads an array of `unsigned char` through a `uint32_t` lvalue (aliasing violation), and `offset` may leave the address misaligned (undefined to convert, and a fault on cores without unaligned load support such as Cortex-M0). It also assumes the host byte order.

### 5.2 What is allowed

The character-type exception is one-way. Any object may be inspected as `unsigned char`, but a `char` array does not thereby become a `uint32_t`.

`memcpy` copies bytes, which is exactly what you mean, and compilers turn a small fixed-size `memcpy` into one load or store where the target permits:

```c
/* examples/type_punning.c */
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
```

For data with a defined wire format, assemble values from bytes. It fixes aliasing, alignment and byte order together:

```c
/* examples/type_punning.c */
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
```

In C (not C++), storing one union member and reading another reinterprets the bytes and is allowed (the footnote to §6.5.2.3). It works through the union object; taking pointers to the members and passing them around brings the aliasing rule back.

Structure layout, padding and endianness are covered in [chapter 5](../05-structs-unions-layout-endianness/README.md).

### 5.3 `-fno-strict-aliasing`

`-fstrict-aliasing` is on at `-O2` in GCC. The Linux kernel builds with `-fno-strict-aliasing` because it casts between types deliberately in many places and prefers to give up the optimization. With the flag, our demo returns 0 again. Many embedded projects do the same. It is a legitimate engineering choice when it is documented; it is not a licence for code meant to be portable. GCC's `-Wstrict-aliasing` catches the blatant `*(uint32_t *)&f`; Clang 18 did not warn on the same file.

## 6. Order of evaluation and sequencing

C11 describes ordering with the relation **sequenced before**; older texts speak of **sequence points**. Where a sequence point lies between two evaluations, all value computations and side effects of the first are complete before the second begins (Annex C lists them). The main ones:

- between full expressions (the `;`, the controlling expression of `if` and `while`, each clause of `for`);
- after the first operand of `&&`, `||`, `?:` and the comma operator;
- after a function's arguments have been evaluated and before the call.

So `if (p != NULL && p->ready)` is safe: `&&` evaluates left to right and stops early.

Elsewhere, operand order is **unspecified**: in `f() + g()`, in `a[i()] = j()`, and among function arguments. The commas separating arguments are not comma operators.

It becomes **undefined** when a scalar object is modified twice, or modified and also read for another purpose, with nothing sequencing the two (C11 §6.5):

```c
i = i++ + 1;          /* two unsequenced modifications            */
a[i] = i++;           /* modification unsequenced with index read */
send(q[n++], q[n++]); /* two modifications among arguments        */
x = i++ && i++;       /* fine: && sequences its operands          */
i = i + 1;            /* fine: the read feeds the value stored    */
```

The cure is always the same: one side effect per statement.

```c
uint8_t hi = next_byte();
uint8_t lo = next_byte();
uint16_t word = (uint16_t)(hi << 8 | lo);   /* order is now explicit */
```

Written as `(next_byte() << 8) | next_byte()`, the program is not undefined, but the byte order of the result is the compiler's choice. That is a bug that appears on the day you change toolchains.

## 7. Writing overflow-safe code

The principle: **validate before you compute, or compute in a type that cannot overflow.** Detecting overflow afterwards is too late for signed types and easy to get wrong for unsigned ones.

### 7.1 Precondition checks

For addition, rearrange the inequality so that the check itself cannot overflow:

$$a + b > \mathtt{MAX} \iff a > \mathtt{MAX} - b \qquad (b > 0)$$

```c
/* examples/safe_math.h */
    if ((b > 0 && a > INT32_MAX - b) || (b < 0 && a < INT32_MIN - b)) {
        return false;
    }
    *out = a + b;
```

For multiplication of sizes, divide instead of multiplying:

```c
/* examples/safe_math.h */
    if (b != 0 && a > SIZE_MAX / b) {
        return false;
    }
    *out = a * b;
```

Check $a \cdot b \le M$ as $a \le \lfloor M / b \rfloor$; the two are equivalent for nonnegative integers.

For ranges, never add the untrusted values together. To test that $[\text{offset}, \text{offset}+\text{len})$ fits in `cap` bytes:

```c
return offset <= cap && len <= cap - offset;
```

The first condition guarantees the subtraction cannot wrap. The same shape works for pointers: `len <= (size_t)(end - p)` rather than `p + len > end`, because merely *forming* a pointer past one-past-the-end is undefined, and a compiler may assume it did not happen.

### 7.2 Widening

If a wider type holds every possible intermediate, compute there and check once. Two `int16_t` values sum within `int32_t`; two `uint32_t` values multiply within `uint64_t`. State the bound in a comment. On a 32-bit MCU, 64-bit addition is cheap and 64-bit division is a library call, so this is a design choice, not a default.

### 7.3 Saturating arithmetic

In signal processing and control, a clamped value is usually far better than a wrapped one: a motor command that saturates at full scale is survivable, one that flips to full reverse is not.

```c
/* examples/safe_math.h */
    int32_t wide = (int32_t)a + (int32_t)b; /* cannot overflow int32_t */
    if (wide > INT16_MAX) {
        return INT16_MAX;
    }
    if (wide < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)wide;
```

Cortex-M4 has saturating instructions (`SSAT`, `QADD` and relatives), reachable through CMSIS intrinsics.

### 7.4 Compiler builtins and C23

GCC and Clang (including Apple's) provide `__builtin_add_overflow`, `__builtin_sub_overflow` and `__builtin_mul_overflow`. Each computes the result as if with unlimited precision, stores it wrapped to the destination type, and returns true if it did not fit. Operand and destination types may differ, which removes a whole class of conversion mistakes, and the generated code typically just tests the processor's overflow or carry flag.

```text
200 + 100 into uint8_t: overflow=1, stored=44
```

C23 standardizes the idea as `ckd_add`, `ckd_sub` and `ckd_mul` in `<stdckdint.h>`; note the result pointer comes **first**. Clang 18 ships the header and GCC 14 does; GCC 13 does not. `make c23 CC=clang` runs the demo.

### 7.5 Size computations for allocation

`calloc(n, size)` must fail if the product cannot be represented, so prefer it to `malloc(n * size)`. It covers only one multiplication. For a header followed by an array:

```c
/* examples/safe_math.h */
    if (__builtin_mul_overflow(count, elem, &body) ||
        __builtin_add_overflow(header, body, &total)) {
        return NULL;
    }
    return malloc(total);
```

On a 32-bit target `size_t` is 32 bits, so a 32-bit count from a file and an element size of 8 overflow at $2^{29}$ elements. Code that was "safe in practice" on a 64-bit host is exploitable after the port.

### 7.6 Rules that prevent most bugs

1. Validate untrusted integers against their legal range **as soon as they are read**, before any arithmetic.
2. Use unsigned types for bytes, bit patterns and sizes; do not mix them with signed values in one expression without an explicit range check.
3. Convert to the wide or unsigned type **before** shifting or multiplying.
4. Check by subtraction or division, never by the sum or product you are trying to protect.
5. Treat every cast as a claim that the value fits, and be able to say why.

## 8. Tools

No tool finds all undefined behaviour. Know what each one sees.

### 8.1 Warnings

Run both compilers; they overlap only partly. `make warnings` in `examples/` shows this on real files:

```text
# gcc 13.3 -Wall -Wextra -Wconversion
bug_conversions.c:17:21: warning: comparison of integer expressions of different signedness: 'int' and 'unsigned int' [-Wsign-compare]
bug_conversions.c:22:15: warning: comparison of promoted bitwise complement of an unsigned value with constant [-Wsign-compare]
bug_conversions.c:33:23: warning: conversion from 'int32_t' {aka 'int'} to 'uint16_t' {aka 'short unsigned int'} may change value [-Wconversion]
```

Clang reports lines 17 and 33 but not 22; GCC sees line 22 but, in `msg_vuln.c`, misses two narrowing conversions that Clang reports. `-Wconversion` (which includes `-Wsign-conversion` for C) is noisy when added to an old code base and cheap when a project starts with it.

### 8.2 UndefinedBehaviorSanitizer

`-fsanitize=undefined` inserts run-time checks. A report has a location, the kind of violation and the offending values:

```text
ub_signed_overflow.c:13:14: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
ub_signed_overflow.c:20:35: runtime error: signed integer overflow: 2147483646 + 3 cannot be represented in type 'int'
ub_null_check.c:17:9: runtime error: member access within null pointer of type 'const struct device'
ub_shift.c:12:15: runtime error: shift exponent 32 is too large for 32-bit type 'unsigned int'
```

Read `file:line:column`, then the operands, then the type: the type is often the surprise (`int` where you thought you had unsigned). The first two lines came from Clang; GCC's build reported only line 20, because its front end had already folded `x + 1 > x`, leaving no addition to instrument. **A sanitizer checks the code that is generated, on the inputs you run.**

By default UBSan prints and continues. In tests add `-fno-sanitize-recover=all` so a report fails the run; add `-g` for line numbers.

Clang has two extra groups that are *not* part of `undefined`, because what they report is legal C: `-fsanitize=implicit-conversion` and `-fsanitize=unsigned-integer-overflow`. They are excellent for hunting logic bugs:

```text
msg_vuln.c:15:19: runtime error: implicit conversion from type 'int' of value 65535 (32-bit, signed) to type 'int16_t' (aka 'short') changed the value to -1 (16-bit, signed)
```

On a microcontroller there is no runtime to print with. Compile with `-fsanitize=signed-integer-overflow -fsanitize-undefined-trap-on-error` and each check becomes a branch to an undefined instruction, which raises a fault you can debug. For Cortex-M4, `arm-none-eabi-gcc -O2` turns `a + b` into:

```text
        adds    r0, r0, r1
        bvs     .L6          @ overflow flag set
        bx      lr
.L6:    .inst   0xdeff       @ undefined instruction
```

### 8.3 AddressSanitizer

`-fsanitize=address` tracks which bytes are addressable and catches out-of-bounds and use-after-free accesses. The report gives the access kind and size, the stack of the bad access, then the block it was near and where that block was allocated; the worked example below reads two. Combine it with UBSan: `-fsanitize=address,undefined`. Neither detects reads of uninitialized memory. For that, use Valgrind Memcheck or Clang's MemorySanitizer, both mainly Linux tools.

### 8.4 Static analysis

Static analyzers reason about paths without running them. On the demo files:

```text
ub_null_check.c:17:9: warning: dereference of NULL 'p' [CWE-476] [-Wanalyzer-null-dereference]     (gcc -fanalyzer)
ub_uninit.c:14:5: warning: Undefined or garbage value returned to caller [clang-analyzer-core.uninitialized.UndefReturn]   (clang-tidy)
ub_shift.c:12:15: error: Shifting 32-bit value by 32 bits is undefined behaviour [shiftTooManyBits]   (cppcheck)
```

They find paths your tests never take, and they miss things and report false positives. Run them in CI alongside, not instead of, sanitizer-enabled tests.

| Tool | Finds | Cannot find |
|---|---|---|
| Warnings | suspicious conversions and comparisons, some uninitialized uses | anything that depends on run-time values |
| UBSan | overflow, shift, null, bounds of known arrays, alignment | paths not executed, aliasing violations, unsequenced modification |
| ASan | out-of-bounds and lifetime errors | uninitialized reads, logic bugs that stay in bounds |
| Static analysis | errors on unexecuted paths | many inter-procedural and value-dependent bugs |
| Tests with boundary values | wrong results from defined-but-wrong arithmetic | whatever you did not think to test |

## 9. From integer bug to memory corruption

An integer bug is rarely the damage itself. It is the step that makes a bounds check lie.

```mermaid
flowchart LR
    A["Attacker controls<br/>a length or count"] --> B["Arithmetic or conversion<br/>changes its value<br/>(wrap, truncate, sign)"]
    B --> C["Check or allocation<br/>uses the changed value"]
    C --> D["Copy or loop uses<br/>the original or a<br/>differently converted value"]
    D --> E["Out-of-bounds<br/>read or write"]
```

The signature to look for in review is **one quantity, two types**: a value is checked as one thing and used as another. The classic allocation form:

```c
n = read_u32(packet);                 /* attacker: 0x40000001           */
table = malloc(n * sizeof(uint32_t)); /* 32-bit size_t: allocates 4     */
for (i = 0; i < n; i++)               /* writes 0x40000001 elements     */
    table[i] = read_u32(packet);
```

With 32-bit `size_t`, $n \cdot 4 = 2^{32} + 4 \equiv 4 \pmod{2^{32}}$. The allocation succeeds, the loop trusts `n`, and the heap is overwritten with attacker-chosen data. In MITRE's catalogue this is CWE-190 (integer overflow) leading to CWE-680 (buffer overflow).

The read direction matters as much: a length that is too large makes a program send back memory it should not.

## Worked example

### The format and the parser

A sensor gateway receives messages over a serial link:

```text
 offset   0        1     2       3 ........ 3+len-1    3+len
        +--------+-------------+---------------------+----------+
        | type   | length (LE) | payload (len bytes) | checksum |
        +--------+-------------+---------------------+----------+
```

The payload limit is 64 bytes. The first implementation (`examples/msg_vuln.c`) reads naturally:

```c
/* examples/msg_vuln.c  (DELIBERATELY VULNERABLE) */
    int16_t len = buf[1] | (buf[2] << 8);     /* BUG: 0xFFFF becomes -1 */
    if (len > (int)MSG_MAX_PAYLOAD) {         /* -1 is not greater than 64 */
        return MSG_ERR_TOO_LONG;
    }
    if (len + (int)MSG_OVERHEAD > (int)avail) {
        return MSG_ERR_SHORT;
    }
    out->type = buf[0];
    out->len = len;
    memcpy(out->payload, buf + MSG_HEADER_SIZE, len); /* -1 -> SIZE_MAX */
```

Trace the value `0xFFFF`:

| Step | Type | Value |
|---|---|---|
| `buf[1] \| (buf[2] << 8)` | `int` | 65535 |
| stored in `len` | `int16_t` | -1 (implementation-defined conversion) |
| `len > 64` | `int` | false |
| `len + 4 > 8` | `int` | $3 > 8$, false |
| third argument of `memcpy` | `size_t` | $2^{64}-1$ |

Every check passed, because every check saw -1, and the copy saw eighteen quintillion. `make exploit` runs it under AddressSanitizer (paths shortened):

```text
parsing 8 bytes with msg_parse_v1
==30343==ERROR: AddressSanitizer: negative-size-param: (size=-1)
    #1 0x560e71dd6db4 in msg_parse_v1 examples/msg_vuln.c:24
    #2 0x560e71dd67cc in main examples/msg_exploit.c:30
```

### The one-word fix that is not a fix

"The length is signed; make it unsigned."

```c
/* examples/msg_vuln.c  (DELIBERATELY VULNERABLE) */
    uint16_t len = buf[1] | (buf[2] << 8);
    uint16_t total = len + MSG_OVERHEAD;      /* BUG: truncated to 16 bits */
    if (total > avail) {
        return MSG_ERR_SHORT;
    }
    if (total > MSG_MAX_PAYLOAD + MSG_OVERHEAD) {
        return MSG_ERR_TOO_LONG;
    }
```

With `len = 0xFFFE`, `total` is $65534 + 4 = 65538 \equiv 2 \pmod{2^{16}}$. Both checks examine 2; the copy uses 65534.

```text
parsing 8 bytes with msg_parse_v2
==30348==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000018 at pc 0x7f4fd7afb42e
READ of size 65534 at 0x502000000018 thread T0
    #1 0x55c0ba761276 in msg_parse_v2 examples/msg_vuln.c:43
0x502000000018 is located 0 bytes after 8-byte region [0x502000000010,0x502000000018)
```

On a microcontroller neither run would print anything. The copy would march through RAM until it hit an unmapped address, after overwriting whatever lay in between.

### The corrected parser

```c
/* examples/msg.c */
    size_t len = (size_t)buf[1] | (size_t)buf[2] << 8;

    /* 1. Limit the untrusted value first: every later sum is then small. */
    if (len > MSG_MAX_PAYLOAD) {
        return MSG_ERR_TOO_LONG;
    }
    /* 2. Compare against what is left. avail >= MSG_OVERHEAD, so the
     *    subtraction cannot wrap. */
    if (len > avail - MSG_OVERHEAD) {
        return MSG_ERR_SHORT;
    }
```

Three properties make this correct, and you should be able to state them for any parser you write:

1. `len` has one type from extraction to use, wide enough for every encodable value.
2. The untrusted value is bounded **before** it takes part in arithmetic.
3. The availability check subtracts a constant already known to be no larger than `avail`, so nothing can wrap.

The only narrowing, `(uint16_t)len`, happens after `len <= 64` is established. The checksum loop wraps modulo 256 on purpose and says so.

`make run` prints:

```text
valid                  -> MSG_OK type=1 len=2 "ok"
bad checksum           -> MSG_ERR_CHECKSUM
length 0xFFFF          -> MSG_ERR_TOO_LONG
length 0xFFFE          -> MSG_ERR_TOO_LONG
length 32, 5 bytes     -> MSG_ERR_SHORT
```

`make test` (and `make SAN=1 test`) runs `test_msg.c`, which covers every legal length, every truncation of each, one length over the limit, every 16-bit length from 5 to 65535 against a short buffer, and 20,000 reproducible pseudo-random inputs. Each input is copied into a heap block of its exact size so that ASan can see a one-byte over-read. That last detail matters: a test that parses from a large static buffer would pass with several of these bugs present.

The compiler had warned about the vulnerable version all along. `make CC=clang warnings` reports the `int` to `int16_t` narrowing on line 15, the sign change in the `memcpy` argument on line 24 and the truncation of `total` on line 33.

## Common mistakes

**1. Checking for signed overflow after it happens.**
*Symptom:* an overflow check works in a debug build and never triggers in release.
*Cause:* `a + b < a` with signed operands is assumed false, so it is deleted.
*Fix:* test the operands first (`a > INT_MAX - b`) or use `__builtin_add_overflow`.
*Earlier:* UBSan tests with `INT_MAX` inputs; review any comparison of a sum with one of its own terms.

**2. A signed/unsigned comparison.**
*Symptom:* a negative reading is treated as above the limit, or `len < sizeof hdr` lets a negative length through.
*Cause:* the signed operand is converted to unsigned.
*Fix:* reject negatives explicitly, then compare in one signedness.
*Earlier:* `-Wsign-compare -Werror` from the first commit.

**3. Assuming small unsigned types stay unsigned.**
*Symptom:* `~byte == value` is never true; a `uint16_t` product is garbage or UBSan reports signed overflow.
*Cause:* promotion to `int`.
*Fix:* cast an operand to `uint32_t` before the operation, or cast the result back to the narrow type before comparing.
*Earlier:* `-Wconversion`; ask "what is the type after promotion?" in review.

**4. Loop bounds that subtract from a `size_t`.**
*Symptom:* a crash or hang only on empty or very short input.
*Cause:* `n - 1` with `n == 0` is `SIZE_MAX`.
*Fix:* `while (n > 0 && ...)`, `for (i = n; i-- > 0;)`, or compare before subtracting.
*Earlier:* always test lengths 0 and 1.

**5. Widening after the arithmetic.**
*Symptom:* a time, size or frequency calculation is correct for small values and wrong for large ones.
*Cause:* the operation was done in 32 bits; the 64-bit destination only received the wrapped result.
*Fix:* cast the first operand: `(uint64_t)a * b`.
*Earlier:* test at the largest values the inputs can hold; no warning flag reliably finds it.

**6. Absolute deadlines on a wrapping counter.**
*Symptom:* timeouts misfire after weeks of uptime (49.7 days for a 32-bit millisecond tick).
*Cause:* `now >= start + timeout` across the wrap.
*Fix:* `now - start >= timeout` in the counter's unsigned type.
*Earlier:* unit-test with the tick starting at `UINT32_MAX - 10`; make the tick source injectable.

**7. Casting a byte buffer to a wider pointer.**
*Symptom:* wrong values only at `-O2`, or a hard fault on some message offsets.
*Cause:* aliasing violation and misalignment.
*Fix:* `memcpy` or byte-wise assembly.
*Earlier:* ban pointer casts of buffers in review; `-fsanitize=alignment` and `-Wcast-align`.

**8. Silencing a conversion warning with a cast.**
*Symptom:* the build is clean and the value is still truncated.
*Cause:* a cast performs exactly the conversion the warning described and tells the compiler it was intended.
*Fix:* range-check first; cast only when you can state why the value fits.
*Earlier:* require a preceding check or a comment for each narrowing cast.

**9. "It works at `-O0`, so the optimizer is broken."**
*Symptom:* behaviour changes with optimization level or compiler version.
*Cause:* almost always UB in your code, sometimes a missing `volatile`; occasionally a real compiler bug.
*Fix:* build with `-fsanitize=address,undefined`; if clean, try `-fno-strict-aliasing` and `-fwrapv` to localize the category, then fix the source.
*Earlier:* run the test suite at more than one optimization level and with two compilers.

## In industry

**Linux kernel.** Builds with `-fno-strict-aliasing`, `-fno-strict-overflow` and `-fno-delete-null-pointer-checks`: a deliberate dialect of C with fewer undefined cases. `include/linux/overflow.h` provides `check_add_overflow`, `check_mul_overflow` and `struct_size()` for allocation sizes, and `include/linux/jiffies.h` provides `time_after()` so that wrapping tick comparisons are written once. It can also be built with UBSAN and KASAN.

**Safety-critical firmware.** MISRA C restricts implicit conversions through its essential type model, precisely to keep promotion and signedness from surprising anyone, and requires every deviation to be documented. The SEI CERT C Coding Standard has a rule family for the subject: INT30-C (unsigned wrap), INT31-C (conversions must not lose or misinterpret data), INT32-C (signed overflow), INT34-C (shift counts), EXP30-C (evaluation order), EXP33-C (uninitialized memory), EXP39-C (incompatible pointer access). Details are in [chapter 12](../12-defensive-c-and-coding-standards/README.md).

**Long-running products.** Counter wrap is a field failure that no short test reveals. The US FAA issued an airworthiness directive in 2015 requiring periodic power cycling of Boeing 787 generator control units because a software counter would overflow after 248 days of continuous power.

**RTOS kernels.** FreeRTOS keeps separate delayed-task lists so that wake-up times beyond the next tick overflow are handled correctly. Reading that code is a good exercise once you reach [RTOS fundamentals](../../04-embedded-systems/17-rtos-fundamentals-and-freertos/README.md).

**Security work.** Fuzzers (libFuzzer, AFL++) are run with ASan and UBSan because the sanitizers turn silent corruption into a crash the fuzzer can record. Code reviewers of protocol parsers look first at every length field and ask what happens at 0, 1, maximum and maximum-plus-one.

## Reading the documentation

**The C standard.** The final standard is sold by ISO; the freely available working draft **N1570** matches C11 closely and is published on the WG14 site (`www.open-std.org/jtc1/sc22/wg14`). Cite clauses, not pages. The ones for this chapter:

| Question | Clause |
|---|---|
| Definitions of the behaviour categories | §3.4 |
| As-if rule, observable behaviour | §5.1.2.3 |
| Unsigned arithmetic is modular | §6.2.5 |
| Rank and promotions | §6.3.1.1 |
| Integer and floating conversions | §6.3.1.3, §6.3.1.4 |
| Usual arithmetic conversions | §6.3.1.8 |
| Sequencing, exceptional conditions, effective type | §6.5 |
| Division, pointer arithmetic, shifts | §6.5.5, §6.5.6, §6.5.7 |
| Lists of unspecified, undefined, implementation-defined | Annex J |

Read a clause in this order: **Constraints** (violations the compiler must diagnose), then **Semantics**. "If X, the behavior is undefined" is explicit; UB also arises when a "shall" outside a Constraints section is violated, and when the standard simply says nothing (§4).

**cppreference** (`en.cppreference.com`, C section) has readable pages titled "Implicit conversions" and "Order of evaluation". Good for orientation; check the clause when it matters.

**GCC manual** (`gcc.gnu.org/onlinedocs`): the chapter *C Implementation-Defined Behavior*, section *Integers*, records what GCC does for signed conversion and right shift. *Options That Control Optimization* covers `-fstrict-aliasing`; *Code Generation Options* covers `-fwrapv` and `-ftrapv`; *Program Instrumentation Options* lists every `-fsanitize=` check; *Integer Overflow Builtins* documents `__builtin_add_overflow`.

**Clang documentation** (`clang.llvm.org/docs`): *UndefinedBehaviorSanitizer* lists each check and which groups include it; *AddressSanitizer* explains report format and options.

**For a target**, the *processor's* behaviour comes from the Arm Architecture Reference Manual for your profile and, for STM32F4 cores, ST's PM0214 programming manual; the *compiler's* choices (signedness of `char`, type widths, alignment) come from the Arm procedure call standard and can be listed with `-dM -E`. Remember which question you are asking: what the CPU does with an overflowing `ADD` says nothing about what the compiler may assume about your C.

## Practical lab

In [lab.md](lab.md) you repair a small telemetry utility library with twelve integer defects: overflow, promotion, shifts, `size_t` underflow, counter wrap, allocation sizes and character signedness. The tests run under ASan and UBSan, and a second target compiles your code with conversion warnings as errors. Plan 1 to 3 hours.

## Exercises

Work through [exercises.md](exercises.md): twelve exercises from classification to a portability analysis for a 16-bit target. Worked solutions are kept separately in `solutions/`; try each exercise first.

## Knowledge check

Take the quiz in [quiz.yaml](quiz.yaml), or run `eng quiz tb-1-07-undefined-behavior-and-integer-rules`. Review the flashcards in `flashcards.yaml` over the following weeks.

## Interview questions

Answer aloud before reading the model answers in `interview.yaml`.

1. What is the difference between undefined, unspecified and implementation-defined behaviour? Give one example of each.
2. Why can a compiler delete an overflow check or a null check that is plainly in the source?
3. What does `-1 < 1u` evaluate to, and why? What about `-1L < 1u`?
4. Two `uint16_t` values are multiplied. Can this be undefined?
5. Write a timeout check that survives the wrap of a 32-bit millisecond counter, and explain why it works.
6. How do you safely read a 32-bit little-endian field from a receive buffer?
7. Review this: `if (offset + len > size) return ERR;`
8. A program works at `-O0` and fails at `-O2`. How do you investigate?

## Summary

- Implementation-defined behaviour is documented and stable; unspecified behaviour is a choice among allowed results; undefined behaviour removes every requirement on the whole execution.
- The optimizer assumes UB does not happen and draws conclusions from that, deleting checks that could only matter in an undefined execution.
- Evaluation is: promote, find a common type, operate, then convert to the destination. The destination does not influence the operation.
- Types narrower than `int` compute as `int`. Mixed signedness at equal rank computes as unsigned.
- Unsigned arithmetic wraps by definition; signed overflow is undefined. Use wraparound for durations and ring counters; guard it everywhere it would corrupt a size.
- Access objects through their own type or a character type; reinterpret with `memcpy` or assemble from bytes.
- One side effect per statement when order matters.
- Bound untrusted values first, then check by subtraction or division.
- Warnings, sanitizers, analyzers and boundary tests each see different defects. Use all of them.

## References

- ISO/IEC 9899:2011, *Programming languages — C*; working draft N1570: §3.4, §4, §5.1.2.3, §6.2.5, §6.3.1, §6.5, §6.8.5, Annex C, Annex J.
- SEI CERT C Coding Standard: INT30-C, INT31-C, INT32-C, INT34-C, EXP30-C, EXP33-C, EXP39-C.
- MITRE Common Weakness Enumeration: CWE-190, CWE-680.
- GCC manual: *C Implementation-Defined Behavior*; *Options That Control Optimization*; *Program Instrumentation Options*; *Integer Overflow Builtins*. `gcc.gnu.org/onlinedocs`
- Clang documentation: *UndefinedBehaviorSanitizer*, *AddressSanitizer*, *MemorySanitizer*. `clang.llvm.org/docs`
- Bryant and O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd edition, chapter 2.
- Kernighan and Ritchie, *The C Programming Language*, 2nd edition, chapter 2 (predates modern optimizers; read it for the operators, not for UB).
- Gustedt, *Modern C*, the chapters on values and data.
- CVE-2009-1897 (Linux `tun` driver null-pointer check removal).
- US Federal Aviation Administration, 2015 airworthiness directive on Boeing 787 generator control units (unverified: cited from memory; document number and wording not checked).
