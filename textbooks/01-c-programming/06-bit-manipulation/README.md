---
id: tb-1-06-bit-manipulation
title: Bit manipulation
type: chapter
domain: c
tags: [bits, bitwise, shifts, masks, registers, fixed-point, crc, endianness]
difficulty: 3
status: draft
prerequisites: [tb-1-01-c-foundations-and-build-process, tb-1-05-structs-unions-layout-endianness]
next: [tb-1-07-undefined-behavior-and-integer-rules]
verified: "examples, exercise solutions and lab reference built with gcc 13 and clang 18 (-std=c11 -Werror) on Linux x86-64 and run, also with ASan+UBSan; lab skeleton fails its tests; Cortex-M4 disassembly from arm-none-eabi-gcc 13.2 -O2; not run on macOS, AVR or any physical hardware"
updated: 2026-12-22
---

# 1.06 — Bit manipulation

> **Why this matters**
> A microcontroller is controlled by writing particular bits at particular addresses, and every binary protocol you parse or emit is a sequence of fields that ignore byte boundaries. A mistake of one shift or one missing parenthesis compiles cleanly, then misconfigures a pin, clears an interrupt you never handled, or works on your laptop and fails on the target. This chapter gives you the number representation, the C rules and a small set of idioms that make bit code predictable.

## Learning objectives

After this chapter you can:

- Convert between binary, hexadecimal and two's complement by hand, sign-extend a value of any width, and decode a register dump.
- Predict the type and value of any bitwise or shift expression, including the effect of integer promotion and operator precedence.
- Name every shift that C11 leaves undefined or implementation-defined, and rewrite it safely.
- Set, clear, toggle and test bits; build masks of 0 to 32 bits; extract and replace multi-bit fields.
- Implement power-of-two, alignment, bit-counting, byte-swap and rotate operations, and say which compile to a single instruction on a Cortex-M4.
- Build an allocation bitmap and a power-of-two ring-buffer index.
- Serialise packed fields into bytes in a stated byte order without C bit-fields.
- Do arithmetic in Q formats with explicit rounding and saturation.
- Implement a CRC with shifts and XOR, and state which errors it detects.

## Prerequisites and where this leads

You need the integer types, `<stdint.h>` and the warning flags from [C foundations and the build process](../01-c-foundations-and-build-process/README.md). Byte order and structure layout are treated in [Structs, unions, layout and endianness](../05-structs-unions-layout-endianness/README.md); this chapter uses them and does not repeat them.

Next, [Undefined behavior and the integer rules](../07-undefined-behavior-and-integer-rules/README.md) generalises the conversion and overflow rules met here. The idioms are used constantly in [Memory-mapped I/O and registers](../../04-embedded-systems/03-memory-mapped-io-and-registers/README.md), and `volatile` is explained in [The preprocessor, linkage and qualifiers](../08-preprocessor-linkage-and-qualifiers/README.md). The hardware view of number representation is in [Computer organization and data representation](../../03-machine-level/01-computer-organization-and-data-representation/README.md).

## 1. Bits, hexadecimal and two's complement

### Positional notation

An $N$-bit word is a row of bits $b_{N-1} \dots b_1 b_0$. Bit 0 is the **least significant bit** (LSB) and bit $N-1$ the **most significant bit** (MSB). Read as an unsigned number, the value is

$$u = \sum_{i=0}^{N-1} b_i \, 2^i, \qquad 0 \le u \le 2^N - 1$$

Bit numbering is part of the vocabulary of every datasheet: "bit 5" means weight $2^5$, and it is the sixth bit from the right.

### Why hexadecimal

Binary is exact but unreadable at 32 bits, and decimal hides the bits: nothing about `2818573312` suggests which bits are set. Base 16 works because $16 = 2^4$. Each hex digit stands for exactly four bits, a **nibble**, independently of its neighbours, so conversion is digit-by-digit substitution with no arithmetic.

| Hex | Bits | Hex | Bits | Hex | Bits | Hex | Bits |
|---|---|---|---|---|---|---|---|
| 0 | 0000 | 4 | 0100 | 8 | 1000 | C | 1100 |
| 1 | 0001 | 5 | 0101 | 9 | 1001 | D | 1101 |
| 2 | 0010 | 6 | 0110 | A | 1010 | E | 1110 |
| 3 | 0011 | 7 | 0111 | B | 1011 | F | 1111 |

Memorise the table through the weights 8-4-2-1: `B` is 11, which is 8+2+1, so `1011`. A byte is two hex digits and a 32-bit word is eight. C has no binary literal before C23, so hex is how you write bit patterns in C11.

### Reading a register dump

A debugger shows peripheral state as 32-bit words. In GDB, `x/4wx 0x40020000` prints four words in hex starting at the base address of GPIOA on an STM32F446, and `p/t value` prints a value in binary. Suppose the first word, the `MODER` register, reads `0xA8000400`. `MODER` holds two bits per pin, so pin $n$ occupies bits $2n+1 : 2n$, with 00 meaning input, 01 output, 10 alternate function and 11 analog.

```text
hex         A    8    0    0    0    4    0    0
binary    1010 1000 0000 0000 0000 0100 0000 0000
bit       31        23        15   11 10  7      0
pins      15 14 13                    5
value     10 10 10                    01
```

Pins 15, 14 and 13 are in alternate-function mode (they are the debug port out of reset) and pin 5 is an output. All other pins are inputs.

Two habits prevent most misreadings. First, expand to nibbles and **then** regroup into field widths, because fields rarely line up with hex digits. Second, notice the units of the dump. `x/4wx` reads words, so the digits are in numeric order. `x/16xb` reads bytes in address order, and on a little-endian core the same word appears as `00 04 00 a8`. Some peripheral registers also change state when read, so dumping a whole peripheral in a debugger is not always harmless; the register descriptions say when.

### Two's complement

To represent negative numbers, two's complement gives the MSB a negative weight:

$$s = -b_{N-1}\,2^{N-1} + \sum_{i=0}^{N-2} b_i \, 2^i, \qquad -2^{N-1} \le s \le 2^{N-1}-1$$

For 8 bits, `1111 1010` is $-128 + 64+32+16+8+2 = -6$. The same pattern read as unsigned is 250, and $250 - 256 = -6$. That is the general rule: when the top bit is set, signed value = unsigned value $- 2^N$.

The reason hardware uses this encoding is that addition, subtraction and the low half of multiplication are **the same circuit** for signed and unsigned operands: all of them are arithmetic modulo $2^N$. Only comparison, division, widening and right shift need to know the signedness.

Negation is "invert and add one": $-x \equiv {\sim}x + 1 \pmod{2^N}$, because $x + {\sim}x$ is all ones, which is $-1$. The range is asymmetric: there is a $-128$ but no $+128$ in 8 bits, so negating the most negative value of a type does not yield a positive number. For `int` that negation is signed overflow, which is undefined.

C11 also permits two obsolete signed encodings for the basic types, but the exact-width types `int8_t` to `int64_t` are required to be two's complement where they exist. C23 makes two's complement mandatory.

### Sign extension

Copying an 8-bit `0xFA` into a 32-bit word can mean two things. **Zero extension** gives `0x000000FA` (250). **Sign extension** copies the MSB into all the new positions and gives `0xFFFFFFFA` ($-6$). C chooses by the signedness of the **source** type: converting `int8_t` sign-extends and converting `uint8_t` zero-extends.

```c
int8_t  s = -6;
uint8_t u = 0xFA;
uint32_t a = (uint32_t)s;   /* 0xFFFFFFFA: value -6 reduced modulo 2^32 */
uint32_t b = (uint32_t)u;   /* 0x000000FA */
```

Sensors often deliver widths that no C type has: a 12-bit temperature, a 20-bit pressure. You must extend those yourself. If `sign` is the mask of the field's top bit, $2^{w-1}$, then a field with that bit set has the value `raw` $- 2^w$. A 12-bit reading `0xF38` is 3896 unsigned, its top bit (`0x800`) is set, so it means $3896 - 4096 = -200$. A compact form often seen is `(raw ^ sign) - sign`, which yields the correct two's complement bit pattern in unsigned arithmetic for a `raw` with no bits above the field. Turning that pattern into a signed type needs care, because converting an unsigned value that does not fit into a signed type is implementation-defined. Exercise 1 practises the arithmetic and the lab asks you to write a fully portable function.

## 2. The operators

### Bitwise is not logical

| Bitwise | Acts on | Logical | Acts on |
|---|---|---|---|
| `a & b` | each bit pair | `a && b` | truth of the whole values; result 0 or 1; short-circuits |
| `a \| b` | each bit pair | `a \|\| b` | same |
| `~a` | every bit inverted | `!a` | 1 if `a == 0`, else 0 |
| `a ^ b` | each bit pair | (none) | |

With `a = 0x0C` and `b = 0x03`, `a && b` is 1 because both are non-zero, while `a & b` is 0 because they share no bit. `&&` also guarantees that its right operand is not evaluated when the left is false; `&` evaluates both, in unspecified order.

XOR deserves attention: `x ^ x == 0`, `x ^ 0 == x`, and it is associative and commutative. It toggles bits, detects differences (`old ^ new` has a 1 wherever something changed, which is how you find which button moved in a port sample), and computes parity.

### Precedence traps

C's precedence puts the bitwise operators in a surprising place. From tighter to looser, the relevant levels are:

1. unary `~ ! -` and casts
2. `* / %`
3. `+ -`
4. `<< >>`
5. `< <= > >=`
6. `== !=`
7. `&`
8. `^`
9. `|`
10. `&&`, then `||`

So the bitwise AND, XOR and OR bind **more loosely than comparison**, and shifts bind **more loosely than addition**.

| You write | C parses | You meant |
|---|---|---|
| `x & MASK == 0` | `x & (MASK == 0)` | `(x & MASK) == 0` |
| `1 << n - 1` | `1 << (n - 1)` | `(1 << n) - 1` |
| `hi << 8 + lo` | `hi << (8 + lo)` | `(hi << 8) + lo` |
| `a & 0xF != b & 0xF` | `a & (0xF != b) & 0xF` | `(a & 0xF) != (b & 0xF)` |

The rule to adopt is not "memorise the table" but **parenthesise every shift and bitwise operation that is mixed with another operator**, and compile with `-Wall -Wextra`, which enables `-Wparentheses` for most of these.

### Shifts

`x << n` moves bits toward the MSB and fills with zeros. For an unsigned `x` it computes $x \cdot 2^n \bmod 2^N$: bits pushed past the top are discarded.

`x >> n` moves bits toward the LSB. There are two kinds of right shift in hardware. A **logical** shift fills with zeros. An **arithmetic** shift fills with copies of the sign bit, which makes it a division by $2^n$ rounding toward minus infinity. For an unsigned left operand C guarantees the logical kind. For a negative signed operand the result is **implementation-defined**. GCC documents that it sign-extends, so `-7 >> 1` is $-4$ there, while `-7 / 2` is $-3$ because C division truncates toward zero. When you need floor division portably, write it without shifting a negative number:

```c
int32_t asr(int32_t v, unsigned n)   /* n in 0..31 */
{
    return v < 0 ? ~(~v >> n) : v >> n;   /* ~v is non-negative when v < 0 */
}
```

### The undefined shifts

C11 section 6.5.7 makes these **undefined behaviour**, meaning the standard places no requirement at all on the program:

| Case | Example (32-bit `int`) | Why it bites |
|---|---|---|
| Negative count | `x << -1` | It does not mean "shift the other way". |
| Count $\ge$ width of the promoted left operand | `1u << 32`, `x >> 32` | Hardware differs in how it treats large counts. |
| Left shift of a negative value | `-1 << 4` | Common in hand-written masks. |
| Signed left shift whose result does not fit | `1 << 31`, `0xFF << 24` | 1 would have to land in the sign bit. |

"Hardware differs" is concrete. x86 uses only the low 5 bits of the count for a 32-bit shift, so a runtime `1u << 32` tends to give 1. Arm Thumb register-specified shifts use the low byte of the count, so the same expression gives 0. The compiler may also fold a constant case into something else entirely, or assume the count is below 32 and delete your range check. Code that "works" on one of these is not correct.

Note the width that counts: it is that of the left operand **after promotion**. `uint8_t x; x << 12` is fine, because `x` became a 32-bit `int`.

`make ub` in `examples/` runs three of these under UndefinedBehaviorSanitizer. The captured output was:

```text
ub_demo_shifts.c:19:21: runtime error: shift exponent 32 is too large for 32-bit type 'unsigned int'
ub_demo_shifts.c:20:15: runtime error: left shift of 1 by 31 places cannot be represented in type 'int'
ub_demo_shifts.c:21:21: runtime error: shift exponent -1 is negative
a=1 b=-2147483648 c=2147483648  (none of these values means anything)
```

## 3. Integer promotion and constant suffixes

### Nothing narrower than `int` is ever operated on

Before almost every arithmetic or bitwise operator, C applies the **integer promotions**: an operand of a type narrower than `int` (`uint8_t`, `int8_t`, `uint16_t` and `int16_t` on 32-bit targets, `char`, narrow bit-fields) is converted to `int` if `int` can hold all its values, which it nearly always can. The operation is done in `int`, which is **signed**, even though you started with an unsigned type.

```mermaid
flowchart LR
    A["uint8_t x = 0x5A"] -->|integer promotion| B["int 0x0000005A"]
    B -->|"~"| C["int 0xFFFFFFA5, value -91"]
    C -->|"compare with 0xA5"| D["false"]
    C -->|"cast to uint8_t"| E["0xA5"]
```

This produces three classic hazards.

**`~` on a narrow type.** `~x` for `uint8_t x = 0x5A` is not `0xA5` but `0xFFFFFFA5`. Assigning it back to a `uint8_t` truncates and hides the problem; comparing it directly does not.

**Shifting a byte to the top.** `uint8_t b = 0x80; uint32_t w = b << 24;` shifts an `int` with value 128 by 24. The mathematical result $2^{31}$ does not fit in `int`: undefined. Cast **before** shifting: `(uint32_t)b << 24`. The same applies when assembling a word from four received bytes, the most common place this appears.

**Widening too late.** `uint64_t m = 1u << 40;` shifts a 32-bit value; the 64-bit destination has no influence on how the right-hand side is evaluated.

`examples/promotion_demo.c` shows the defined cases; its output is:

```text
~x as int     : -91 (0xFFFFFFA5)
~x == 0xA5    : 0
(uint8_t)~x   : 0xA5
top << 24     : 0x80000000
a &= ~1U      : 0x00000000FFFFFFFE
b &= ~1ULL    : 0xFFFFFFFFFFFFFFFE
(f & m) == 0  : 1
f & (m == 0)  : 0
1u << (n - 1) : 8
(1u << n) - 1 : 15
```

### The `1U` / `1UL` / `1ULL` rule

A plain `1` is a signed `int`. **Build masks from an unsigned constant at least as wide as the word you are masking.**

| Constant | Type | Guaranteed width | Width on Cortex-M | On 64-bit Linux/macOS | On AVR (Arduino Uno) |
|---|---|---|---|---|---|
| `1U` | `unsigned int` | 16 | 32 | 32 | **16** |
| `1UL` | `unsigned long` | 32 | 32 | 64 | 32 |
| `1ULL` | `unsigned long long` | 64 | 64 | 64 | 64 |

On an Uno, `1 << 15` is undefined and `1U << 20` shifts by more than the width. `UINT32_C(1)` and `UINT64_C(1)` from `<stdint.h>` name the width you want directly. `1UL << 40` is the portability trap in the other direction: correct on your laptop, undefined on the microcontroller.

The third pair of lines in the output above shows why width matters even for clearing. `~1U` is the 32-bit value `0xFFFFFFFE`; converted to 64 bits it is zero-extended, so `a &= ~1U` also clears bits 32 to 63. (`~1`, a signed `int` with value $-2$, would sign-extend and happen to give the right answer, which is why the bug appears only after someone "fixes" the constant by adding `U`.)

## 4. The canonical idioms

### Single bits

```c
#define BIT(n)  (UINT32_C(1) << (n))      /* n in 0..31 */

reg |=  BIT(5);              /* set    */
reg &= ~BIT(5);              /* clear  */
reg ^=  BIT(5);              /* toggle */
if ((reg & BIT(5)) != 0u)    /* test   */
```

Each follows from one row of a truth table: OR with 1 forces 1, AND with 0 forces 0, XOR with 1 inverts, and each of the three leaves a bit alone when the mask bit has the neutral value. Test with `!= 0`, never `== 1`: `reg & BIT(5)` is either 0 or 32.

With a multi-bit mask, `(reg & m) != 0` means "**any** of these bits" and `(reg & m) == m` means "**all** of them".

### A mask of $n$ bits

`(1u << n) - 1u` gives $n$ ones: $2^n$ is a single 1 at position $n$, and subtracting one borrows through all the zeros below it. It breaks at $n = 32$, where the shift is undefined. Handle that case explicitly:

```c
/* examples/fieldlib.c */
uint32_t bf_low_mask(unsigned width)
{
    /* (1u << 32) would be undefined, so the full width is a special case. */
    return width >= 32u ? UINT32_MAX : (UINT32_C(1) << width) - 1u;
}
```

`UINT32_MAX >> (32 - width)` is the other common form; it handles 32 but breaks at width 0, which would shift by 32.

### Extracting and inserting a field

A **field** is a run of `width` adjacent bits whose lowest bit is at `pos`.

```text
          31                pos+width-1      pos             0
          +----------------+------------------+--------------+
  word    |   other bits   |      field       |  other bits  |
          +----------------+------------------+--------------+
  mask      0 0 0 ... 0 0    1 1 1 ... 1 1 1    0 0 ... 0 0
```

To **read** it, bring it down to bit 0 and discard what is above: `(word >> pos) & low_mask(width)`.

To **write** it, you cannot just OR the new value in, because OR can only turn bits on: writing `01` over `10` would give `11`. First clear the field, then set it:

```c
word = (word & ~(low_mask(width) << pos)) | ((value & low_mask(width)) << pos);
```

The `& low_mask(width)` on `value` decides what happens when the value is too big. Masking truncates silently; rejecting the value, as `bf_set` in the worked example does, reports the bug where it happens. Either is defensible. Letting an oversized value spill into the neighbouring field is not.

### The CMSIS position/mask style

CMSIS (Arm's standard headers, completed by each vendor) describes every field with a pair of macros. From `stm32f446xx.h`:

```c
#define GPIO_MODER_MODER5_Pos  (10U)
#define GPIO_MODER_MODER5_Msk  (0x3UL << GPIO_MODER_MODER5_Pos)   /* 0x00000C00 */
```

`_Pos` is the shift and `_Msk` is the mask already in position. Configuring PA5 as an output is therefore:

```c
GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER5_Msk)
             | (1UL << GPIO_MODER_MODER5_Pos);
```

The vendor header also provides `MODIFY_REG(REG, CLEARMASK, SETMASK)` for this pattern, and the core header provides `_VAL2FLD(field, value)` and `_FLD2VAL(field, value)`, which paste `_Pos` and `_Msk` onto a field name. Two warnings. `_VAL2FLD` masks, so it truncates silently. And the `_0`, `_1` macros such as `GPIO_MODER_MODER5_0` are the individual bits of the field: `MODER |= GPIO_MODER_MODER5_0` selects output only if the field was already 00.

### One source line, several bus accesses

`GPIOA->MODER = (GPIOA->MODER & ~m) | v;` is a load, two logic operations and a store. Writing it as `MODER &= ~m; MODER |= v;` produces two loads and two stores, and between them the hardware sees the field as 00, which for some registers is a real, unwanted configuration. Compute the new value once and write once.

Even one statement is not **atomic**. If an interrupt handler modifies the same register between your load and your store, your store erases its change:

```mermaid
sequenceDiagram
    participant M as main loop
    participant R as register
    participant I as interrupt handler
    M->>R: load (reads 0x00)
    Note over M: computes 0x00 with bit 0 set
    I->>R: load (reads 0x00)
    I->>R: store 0x80 (sets bit 7)
    M->>R: store 0x01
    Note over R: bit 7 is lost
```

The remedies are to disable the interrupt around the update, or to use hardware that avoids the read altogether. STM32 GPIO has a write-only bit set/reset register, `BSRR`: writing 1 to bit $n$ (0 to 15) sets output $n$, writing 1 to bit $n+16$ resets it, and zeros do nothing. `GPIOA->BSRR = GPIO_BSRR_BS5;` is one store and cannot lose anyone's update. Cortex-M3/M4 parts may also implement **bit-banding**, an alias region in which each word maps to one bit. See [Interrupts and exceptions](../../04-embedded-systems/05-interrupts-and-exceptions/README.md).

### Flags that are cleared by writing

Status registers often do not behave like memory. Reference manuals label each bit with an access type. An `rc_w1` bit is read normally and **cleared by writing 1**; writing 0 does nothing. The STM32 `EXTI->PR` pending bits work this way. So this innocent line is wrong:

```c
EXTI->PR |= EXTI_PR_PR13;   /* WRONG: reads every pending bit and writes them back */
EXTI->PR  = EXTI_PR_PR13;   /* right: acknowledges line 13 only */
```

The first form writes 1 to every flag that happened to be pending and clears events you never handled. An `rc_w0` bit is the mirror image, cleared by writing 0 while writing 1 is ignored; `TIM2->SR = ~TIM_SR_UIF;` clears only the update flag. Before writing any register, read the access type of every bit in it.

## 5. Bit tricks worth knowing

Each of these replaces a loop or a division. Learn the reason, not just the line. The functions are in `examples/bittricks.h`, and `make test` exercises the main ones.

### The lowest set bit

Subtracting 1 from `x` turns its lowest 1 into 0 and every 0 below it into 1, leaving the bits above unchanged:

```text
x           = 1011 0100
x - 1       = 1011 0011
x & (x-1)   = 1011 0000    lowest 1 removed
x & -x      = 0000 0100    lowest 1 isolated
```

`x & -x` works because $-x = {\sim}x + 1$: inverting makes all the bits disagree with `x`, and adding 1 carries back up to exactly the lowest 1 of `x`, where they agree again. With unsigned types write `0u - x`.

Uses: `while (pending) { handle(ctz(pending)); pending &= pending - 1u; }` visits only the set bits of an interrupt pending word, in ascending order.

### Powers of two and alignment

A power of two has exactly one bit set, so `x != 0 && (x & (x - 1)) == 0`. Forgetting `x != 0` accepts zero.

To **align** an address down to a multiple of $a = 2^k$, clear the low $k$ bits: `x & ~(a - 1)`. To align up, first add $a-1$ so anything not already aligned crosses into the next block: `(x + a - 1) & ~(a - 1)`. For $x = 13$, $a = 8$: down gives 8, up gives $(13+7)\,\&\,{\sim}7 = 16$. DMA buffers, flash pages, stack frames and allocator blocks all need this. Two conditions apply: `a` must be a power of two, and the addition must not wrap. Also make the mask as wide as `x`; exercise 7 is about what happens otherwise.

To **round up to a power of two**, subtract 1, then copy the highest set bit into every position below it with `x |= x >> 1; x |= x >> 2; ... x >> 16;`, then add 1. Each step doubles the length of the run of ones, so five steps cover 32 bits. The initial subtraction keeps exact powers unchanged. Inputs above $2^{31}$ have no 32-bit answer and the function returns 0, so callers must check.

### Counting bits

**Population count** is the number of ones. The portable fallback adds neighbouring bits in parallel: first 16 two-bit counts, then 8 four-bit counts, then 4 byte counts, and a multiplication sums the bytes into the top byte.

```c
/* examples/bittricks.h */
static inline unsigned popcount32(uint32_t x)
{
    x = x - ((x >> 1) & 0x55555555u);                  /* 16 two-bit counts */
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);  /* 8 four-bit counts */
    x = (x + (x >> 4)) & 0x0F0F0F0Fu;                  /* 4 byte counts     */
    return (unsigned)((x * 0x01010101u) >> 24);        /* sum in top byte   */
}
```

**Count leading zeros** (`clz`) locates the highest set bit: for non-zero `x`, $\lfloor \log_2 x \rfloor = 31 - \text{clz}(x)$. **Count trailing zeros** (`ctz`) locates the lowest. GCC and Clang offer `__builtin_popcount`, `__builtin_clz` and `__builtin_ctz`, which take `unsigned int` (use the `ll` versions for 64 bits). The result of `__builtin_clz(0)` and `__builtin_ctz(0)` is **undefined**, even though the underlying instruction may give 32, so test for zero. On a Cortex-M4, CMSIS exposes `__CLZ` and `__RBIT`, and `ctz` is `__CLZ(__RBIT(x))`. Smaller cores such as Cortex-M0 have no `CLZ` instruction and the builtin becomes a library routine. C23 adds `<stdbit.h>` with functions such as `stdc_count_ones` and `stdc_trailing_zeros` that are defined for zero; this repository targets C11, so wrap the builtins with a fallback:

```c
static inline unsigned ctz_fast(uint32_t x)
{
    if (x == 0u) { return 32u; }
#if defined(__GNUC__)
    return (unsigned)__builtin_ctzl(x);   /* unsigned long has >= 32 bits */
#else
    return ctz32(x);
#endif
}
```

**Parity** is whether the number of ones is odd. XOR-ing the two halves of a word preserves parity, so fold 32 bits to 16, 8, 4, 2 and 1.

### Byte swap, bit reversal, rotate

A **byte swap** converts between little and big endian: each byte is shifted to its mirror position and masked. **Bit reversal** swaps adjacent bits, then adjacent pairs, then nibbles, then bytes: divide and conquer in $\log_2 32 = 5$ levels. It is needed when a peripheral or protocol sends bits in the opposite order to the one your algorithm assumes.

A **rotate** shifts bits out of one end and back into the other. C has no operator for it, and the obvious `(x << n) | (x >> (32 - n))` shifts by 32 when `n` is 0. This form is defined for every `n`:

```c
/* examples/bittricks.h */
static inline uint32_t rotl32(uint32_t x, unsigned n)
{
    n &= 31u;                                  /* never shift by 32 */
    return (x << n) | (x >> ((32u - n) & 31u));
}
```

### Write clear code first

Compilers recognise these patterns. Compiled with `arm-none-eabi-gcc 13.2 -mcpu=cortex-m4 -mthumb -O2`, a shift-and-mask field read, a clear-then-set field write and a four-shift byte swap became:

```text
get4at8:   ubfx  r0, r0, #8, #4     @ unsigned bit-field extract
set4at8:   bfi   r0, r1, #8, #4     @ bit-field insert
swap:      rev   r0, r0             @ byte reverse
```

So the portable expression costs nothing here. Use a builtin when the compiler cannot infer the operation (counting zeros), and measure before replacing readable code with something clever.

## 6. Bits as data structures

### Flags

A set of up to 32 independent booleans fits in one word. Declare the members as masks, then union is `|`, intersection `&`, difference `a & ~b`, and subset test `(a & b) == b`.

```c
#define EV_RX_READY  BIT(0)
#define EV_TX_DONE   BIT(1)
#define EV_TIMEOUT   BIT(2)
```

This is how RTOS event groups and `open(2)` flags are passed: one register-sized argument, several independent choices.

### Bitmaps

A **bitmap** (bitset) records one boolean per item in an array of words: item $i$ is bit $i \bmod 32$ of word $\lfloor i / 32 \rfloor$. For a power-of-two word size the compiler turns the division and remainder into a shift and a mask.

$$\text{words needed} = \left\lceil \frac{n}{32} \right\rceil = \left\lfloor \frac{n + 31}{32} \right\rfloor$$

As an **allocation map** for fixed-size blocks, a bitmap costs one bit per block, compared with at least a pointer per block for a free list built outside the blocks, and it detects a double free trivially because the bit is already clear. The price is a search: finding a free block is linear in the number of words, although each comparison skips 32 blocks, and `ctz(~word)` then picks the block without a loop. Filesystems use block bitmaps, and kernels use them for physical pages and interrupt numbers.

```mermaid
flowchart TD
    A[start at word 0] --> B{"~word == 0?"}
    B -- "yes: all 32 in use" --> C{more words?}
    C -- yes --> D[next word] --> B
    C -- no --> F[pool full]
    B -- no --> E["i = 32*w + ctz(~word)"]
    E --> G{"i < nbits?"}
    G -- no --> F
    G -- yes --> H[set bit, return i]
```

The last word usually has bits that correspond to no item. The allocator must never hand them out; the check `i < nbits` does that.

### Ring-buffer index masking

A ring buffer needs `index % capacity`. When the capacity is a power of two, `index & (capacity - 1)` computes the same value for unsigned indices, with no divide instruction. A second benefit matters more. Let `head` and `tail` be **free-running** unsigned counters that are masked only when used to index:

```c
buf[head & (CAP - 1u)] = byte;  head++;        /* producer */
byte = buf[tail & (CAP - 1u)];  tail++;        /* consumer */
size_t used = head - tail;                     /* 0 .. CAP */
```

Because unsigned subtraction is modulo $2^N$, `head - tail` stays correct after the counters wrap, full (`used == CAP`) and empty (`used == 0`) are distinct without wasting a slot, and the mask stays continuous across the wrap because `CAP` divides $2^N$. With counters narrower than `int`, cast the difference back to the counter type. Making a ring buffer safe between an interrupt and the main loop needs more than this (ordering and `volatile` or atomics), covered in later chapters.

## 7. Packing protocol fields

### Shifts are endian-independent

Shifts and masks operate on **values**. `v >> 24` is the most significant byte of a 32-bit `v` on every machine. Endianness only appears when you look at the bytes of an object in memory: by casting a pointer, using a union, `memcpy`-ing a whole integer to a byte buffer, or letting hardware do it. So the portable way to produce a wire format is to construct each byte with shifts:

```c
out[0] = (uint8_t)(v >> 24);   /* big-endian, on any host */
out[1] = (uint8_t)(v >> 16);
out[2] = (uint8_t)(v >> 8);
out[3] = (uint8_t)v;
```

and to parse with `(uint32_t)in[0] << 24 | (uint32_t)in[1] << 16 | (uint32_t)in[2] << 8 | in[3]`, casting each byte before shifting.

`examples/wire_format.c` encodes a made-up six-byte weather report:

```mermaid
flowchart LR
    B0["byte 0<br/>version 3 bits, kind 5 bits"] --> B1["byte 1<br/>flags 4 bits, seq 11..8"]
    B1 --> B2["byte 2<br/>seq 7..0"] --> B3["byte 3<br/>reserved = 0"]
    B3 --> B4["byte 4<br/>temp 15..8"] --> B5["byte 5<br/>temp 7..0"]
```

```c
/* examples/wire_format.c */
out[0] = (uint8_t)((unsigned)REPORT_VERSION << 5 | r->kind);
out[1] = (uint8_t)(r->flags << 4 | r->sequence >> 8);
out[2] = (uint8_t)(r->sequence & 0xFFu);
```

Design points to copy: a written byte-by-byte layout before any code; a version field; range checks before encoding; a reserved byte that senders set to zero and receivers ignore; a signed field whose encoding is stated (two's complement) and decoded by subtracting $2^{16}$, not by an implementation-defined cast.

### Why not bit-fields

C lets you write `struct { unsigned kind:5; unsigned version:3; }`. For private, in-memory flags that is fine. For a wire format or a hardware register it is the wrong tool, because C11 6.7.2.1 leaves to the implementation the things you need fixed: whether bit-fields are allocated from the high or low end of their storage unit, whether a field that does not fit straddles units, and the alignment of the unit. Which types other than `int`, `signed int`, `unsigned int` and `_Bool` are allowed is implementation-defined too, as is whether a plain `int` bit-field is signed. The compiler also chooses the access width, which matters when a register must be accessed as a 32-bit word, and each field assignment is its own read-modify-write, so two assignments cannot be merged safely on write-1-to-clear hardware. ABIs do document their choices, and a vendor header may rely on one compiler's behaviour; your portable protocol code should not. Note that CMSIS device headers use masks.

## 8. Fixed-point arithmetic

### The idea

A **fixed-point** number is an integer with an agreed, implicit scale factor of $2^{-f}$. In the format written **Qm.f**, there are $f$ fraction bits and $m$ integer bits:

$$\text{value} = \frac{\text{raw integer}}{2^{f}}$$

Nothing in the bits records $f$; it is part of the variable's contract, so put it in the name or the type. Conventions differ on whether $m$ counts the sign bit, so always state the total width. "Q15" usually means a signed 16-bit value with 15 fraction bits, range $[-1, 1 - 2^{-15}]$, resolution $2^{-15} \approx 0.0000305$. "Q16.16" is a 32-bit value with 16 bits each side.

Fixed point matters on parts without a floating-point unit, in interrupt handlers where you want to avoid FPU state, where results must be bit-exact across machines, and because many sensors and DSP libraries (CMSIS-DSP `q15_t`, `q31_t`) already speak it.

### The arithmetic rules

**Add and subtract** need equal $f$; then add the raw integers. The sum can need one more bit than the operands.

**Multiply** adds the scales: $(a\,2^{-f})(b\,2^{-f}) = ab\,2^{-2f}$. The raw product has $2f$ fraction bits, so it needs a double-width intermediate and a shift right by $f$.

**Divide** subtracts the scales, so shift the dividend left by $f$ first, in the wider type: `((int64_t)a << f) / b` (for negative `a` multiply by `1 << f` instead of shifting).

**Rounding.** A plain right shift rounds toward minus infinity, a bias that accumulates in filters. Adding $2^{f-1}$ (half of the last kept bit) before shifting rounds to the nearest value, with ties going up, and bounds the error by $2^{-(f+1)}$.

**Overflow.** Wrapping turns a slightly too large positive value into a large negative one, which in a control loop reverses an actuator. **Saturation** clamps to the type's limit instead.

Worked numbers in Q15: $0.75 = 24576$ and $0.5 = 16384$. The product is $402653184$, which has 30 fraction bits. Adding $2^{14}$ and shifting right 15 gives $12288 = 0.375$. Now $(-1) \times (-1)$: $(-32768)^2 = 2^{30}$, which shifts to $32768$, one more than `INT16_MAX`. It is the only Q15 product that overflows, and it must saturate to $32767$.

```c
/* examples/fixed_point.c */
static int16_t q15_mul(int16_t a, int16_t b)
{
    int32_t product = (int32_t)a * b;              /* Q30 */
    return sat16(asr64((int64_t)product + (1 << 14), 15));
}
```

**Scaling a measurement.** A 12-bit ADC code $c$ with a 3.3 V reference represents $c \cdot 3.3 / 4095$ volts (the exact divisor, 4095 or 4096, depends on the converter's transfer function; see its datasheet). In Q16.16, 3.3 is $\text{round}(3.3 \cdot 65536) = 216269$. For $c = 2048$: $2048 \cdot 216269 = 442{,}918{,}912$; add half the divisor, divide by 4095, and get $108161$ = `0x0001A681`, which is 1.650 V. Multiply before dividing to keep precision, and check that the intermediate fits: the maximum, $4095 \cdot 216269$, fits in 32 bits here, but the example computes in 64 so that a larger reference cannot silently overflow.

The output of `examples/fixed_point.c`:

```text
0.75 * 0.5     raw  12288  =  0.375000
-1 * -1        raw  32767  =  0.999969
0.75 + 0.5     raw  32767  =  0.999969
-0.75 * 0.5    raw -12288  = -0.375000
ADC 2048 -> Q16.16 0x0001A681 = 1.650 V
```

## 9. Error detection and Gray code

### Parity and checksums

A **parity bit** makes the total number of ones even (or odd). It detects any odd number of flipped bits and no even number. UARTs offer it in hardware.

A **checksum** adds the bytes, keeping 8 or 16 bits. XOR-ing the bytes is the same as parity computed separately in each bit column. Both are cheap and weak: neither notices reordered bytes, because addition and XOR are commutative. The Internet checksum (RFC 1071) is a 16-bit ones' complement sum, with the same blindness to reordering of 16-bit words.

### CRC

A **cyclic redundancy check** treats the message as a polynomial with coefficients 0 and 1, and computes the remainder of dividing it by a fixed **generator** $G(x)$ of degree $r$:

$$\text{CRC}(x) = M(x)\,x^{r} \bmod G(x)$$

Arithmetic is over GF(2): addition and subtraction are both XOR, with no carries. So long division becomes "shift left; if a 1 fell out of the top, XOR with the polynomial". That is the whole algorithm:

```c
/* examples/crc_demo.c: CRC-8, polynomial 0x07 = x^8 + x^2 + x + 1 */
while (n-- > 0) {
    crc ^= *p++;
    for (int bit = 0; bit < 8; bit++) {
        unsigned shifted = (unsigned)crc << 1;
        if (crc & 0x80u) {
            shifted ^= 0x07u;            /* subtract the polynomial */
        }
        crc = (uint8_t)shifted;
    }
}
```

The $x^8$ term is implicit: it is the bit that falls out. A CRC with $G$ of degree $r$ detects every single-bit error, every burst no longer than $r$ bits and, when $G$ has $(x+1)$ as a factor (as this one does), every odd number of bit errors. It detects other errors with high probability but not certainty, and it offers **no protection against deliberate modification**: anyone can recompute it. That needs a cryptographic authentication code.

"CRC-16" or "CRC-32" alone does not identify an algorithm. You must fix the width, polynomial, initial value, whether bytes are processed MSB first or LSB first (**reflected**), and the final XOR. The IEEE 802.3 CRC-32 is reflected, with reversed polynomial `0xEDB88320`, initial value and final XOR `0xFFFFFFFF`. Verify an implementation with the conventional check input, the nine ASCII characters `123456789`.

The bitwise form takes 8 iterations per byte. A **table-driven** CRC precomputes the effect of each possible byte in a 256-entry table and does one lookup per byte, trading 1 KiB of flash (for CRC-32) for speed; `crc_demo.c` implements both. Many microcontrollers, including STM32, have a CRC peripheral, whose bit order and initial value you must check against your protocol.

```text
CRC-8  check  : 0xF4
CRC-32 bitwise: 0xCBF43926
CRC-32 table  : 0xCBF43926
parity(0x07)  : 1
sum8 good/swapped : 0xA0 0xA0
crc8 good/swapped : 0x1A 0xEF
```

The last two lines are the argument for CRC: swapping two bytes leaves the sum unchanged and changes the CRC.

### Gray code

In a **Gray code**, consecutive values differ in exactly one bit. The reflected binary code is `g = b ^ (b >> 1)`; decoding XORs together all higher bits, which `g ^= g >> 16; g ^= g >> 8; ...` does in five steps.

| n | binary | Gray |
|---|---|---|
| 0 | 000 | 000 |
| 1 | 001 | 001 |
| 2 | 010 | 011 |
| 3 | 011 | 010 |
| 4 | 100 | 110 |
| 5 | 101 | 111 |
| 6 | 110 | 101 |
| 7 | 111 | 100 |

It matters when a multi-bit value is sampled while changing. Going from 3 to 4 in binary flips three bits, and a sampler may catch any mixture, including 7. In Gray code only one bit is in transit, so the reading is either the old or the new value. Absolute position encoders use it, and FPGA asynchronous FIFOs use it to pass pointers between clock domains. A quadrature encoder's two signals form a 2-bit Gray sequence:

```text
A    __|~~~~~|_____|~~~~~|_____
B    _____|~~~~~|_____|~~~~~|__
AB   00 10 11 01 00 10 11 01
```

One direction of rotation walks the sequence forwards and the other backwards; a jump of two states means a sample was missed.

## Worked example

Two small libraries, a register-field accessor and a pool allocator, in `examples/`.

**The field library** describes a field as data, `{pos, width}`, so one function serves every field and the range checks live in one place:

```c
/* examples/fieldlib.c */
bool bf_set(uint32_t *word, bf_field f, uint32_t value)
{
    if (!bf_is_valid(f) || value > bf_low_mask(f.width)) {
        return false;                       /* never truncate silently */
    }
    *word = (*word & ~bf_mask(f)) | (value << f.pos);   /* clear, then set */
    return true;
}
```

**The allocator** uses one bit per buffer. The caller owns the storage, so it can be a static array in firmware with no dynamic allocation:

```c
/* examples/bitmap.c */
bool bitmap_alloc(bitmap *bm, size_t *index)
{
    for (size_t w = 0; w < BITMAP_WORDS(bm->nbits); w++) {
        uint32_t free_bits = ~bm->words[w];
        if (free_bits == 0u) {
            continue;                       /* 32 items skipped at once */
        }
        size_t i = w * 32u + ctz32(free_bits);
        if (i >= bm->nbits) {
            return false;                   /* only padding bits are left */
        }
        bm->words[w] |= bit_of(i);
        *index = i;
        return true;
    }
    return false;
}
```

`examples/worked_example.c` applies the field library to a variable holding the reset value of `GPIOA->MODER`, then drives a 40-buffer pool. Run it with `make && build/cc/worked_example` (the build directory is named after `CC`). Real output:

```text
reset      0xA8000000  1010 1000 0000 0000 0000 0000 0000 0000
PA5 mask   0x00000C00  0000 0000 0000 0000 0000 1100 0000 0000
PA5=out    0xA8000400  1010 1000 0000 0000 0000 0100 0000 0000
PA13 mode = 2 (2 = alternate function)
bf_set(PA5, 4) accepted? no
after      0xA8000400  1010 1000 0000 0000 0000 0100 0000 0000

allocated 35: last id 34, used 35
word[0]    0xFFFFFFFF  1111 1111 1111 1111 1111 1111 1111 1111
word[1]    0x00000007  0000 0000 0000 0000 0000 0000 0000 0111
free(7)  -> 1
free(7)  -> 0  (double free refused)
free(99) -> 0  (out of range)
alloc    -> 7  (lowest free index is reused)
allocated 5 more, then full; used 40 of 40
word[1]    0x000000FF  0000 0000 0000 0000 0000 0000 1111 1111
```

Read it against the text: only bit 10 changed in `MODER`; the oversized value 4 was refused and the word left intact; 35 allocations filled word 0 and three bits of word 1; and the final word 1 is `0xFF`, not `0xFFFFFFFF`, because only 8 of its bits correspond to buffers.

**Testing.** `make test` checks every legal `(pos, width)` pair against a bit-by-bit reference model, and the counting, parity and reversal functions against naive loops on all single-bit patterns and 20,000 pseudo-random words with a fixed seed; byte swap, rotate and Gray code are checked by round trip, which is weaker. The run printed `161942 checks, 0 failures`. This technique, comparing clever code with obviously correct slow code, suits bit manipulation well. Sanitizer builds are `make SAN=1 test`; they go to a separate build directory, so no `make clean` is needed in between.

## Common mistakes

**1. A flag test that is never true (or always true).**
*Symptom:* an `if` on a status bit behaves as though the bit never changes.
*Cause:* `reg & MASK == 0` parses as `reg & (MASK == 0)`, or `(reg & BIT(5)) == 1` compares 32 with 1.
*Fix:* `(reg & MASK) == 0`, `(reg & BIT(5)) != 0`.
*Catch it earlier:* `-Wall -Wextra -Werror`; test with `!= 0` by habit.

**2. A field update that leaves old bits behind.**
*Symptom:* a peripheral mode is right from reset and wrong after reconfiguration.
*Cause:* `reg |= value << pos` without clearing the field first.
*Fix:* clear-then-set in one expression.
*Catch it earlier:* test every field write starting from all ones as well as from zero.

**3. Interrupts or events that vanish.**
*Symptom:* occasionally a second interrupt is never serviced.
*Cause:* `|=` on a write-1-to-clear register acknowledges every pending flag.
*Fix:* plain assignment of only the bit to clear.
*Catch it earlier:* in review, treat any read-modify-write of a status register as a defect until the access types say otherwise.

**4. Correct on the laptop, garbage on the target.**
*Symptom:* masks above bit 15 (AVR) or bit 31 are zero or nonsense.
*Cause:* `1 << n` or `1UL << n` with a type narrower than required on that platform.
*Fix:* `UINT32_C(1)`, `UINT64_C(1)`.
*Catch it earlier:* build host tests with UBSan; ban bare `1 <<` in review; `-Wshift-overflow` catches constant cases.

**5. A comparison with `~x` that always fails.**
*Symptom:* a complement check on a received byte, `if (check == ~data)`, rejects valid frames.
*Cause:* `data` was promoted, so `~data` has all upper bits set.
*Fix:* `check == (uint8_t)~data`.
*Catch it earlier:* unit-test the accept path, not only the reject path; `-Wsign-compare` flags some forms.

**6. One value of `n` breaks a generic function.**
*Symptom:* a mask or rotate works for every width except 0 or 32.
*Cause:* a shift by the full width of the type.
*Fix:* special-case the boundary or mask the count.
*Catch it earlier:* always test widths 0, 1, 31 and 32 under `-fsanitize=undefined`.

**7. A word assembled from bytes is wrong only for large values.**
*Symptom:* 64-bit values built from bytes have the upper half filled with ones or lost.
*Cause:* `b[3] << 24` is computed in signed `int` (undefined when `b[3] >= 0x80`, and in practice sign-extended on widening); `b[4] << 32` shifts by the width.
*Fix:* cast each byte to the destination type before shifting.
*Catch it earlier:* test with bytes `0x80` and `0xFF` in every position.

**8. A checksum that "passes" corrupted data.**
*Symptom:* reordered or doubly flipped data is accepted.
*Cause:* parity, XOR or additive checksum where a CRC was needed, or two ends using different CRC parameters "fixed" by disabling the check.
*Fix:* choose a named CRC, write down all its parameters, test the check value on both ends.
*Catch it earlier:* a shared test vector in both code bases.

## In industry

- **Vendor headers and drivers.** Every CMSIS device header is thousands of `_Pos`/`_Msk` pairs. The Linux kernel uses `BIT()`, `GENMASK(h, l)` and `FIELD_GET`/`FIELD_PREP` (`include/linux/bits.h`, `include/linux/bitfield.h`), the latter checking at compile time that a constant value fits its field.
- **Schedulers.** FreeRTOS ports can keep a bitmap of ready priorities and find the highest with a count-leading-zeros instruction (`configUSE_PORT_OPTIMISED_TASK_SELECTION`), making task selection constant-time.
- **Allocators and filesystems.** The kernel's `bitmap` API and `find_first_zero_bit`; block and inode bitmaps in the ext family of filesystems.
- **Networks and buses.** IPv4 and TCP headers pack sub-byte fields in big-endian order and use the RFC 1071 checksum; Ethernet uses CRC-32; CAN uses a 15-bit CRC in classic frames; USB uses CRC-5 and CRC-16.
- **Safety and review.** MISRA C restricts bitwise operators to essentially unsigned operands and restricts shift counts to the width of the operand, which is this chapter's advice as enforceable rules.
- **Tools.** UBSan for shift errors in host tests, GDB's `p/x`, `p/t` and `x` commands, and a debugger's peripheral register view driven by the vendor's SVD description file.

## Reading the documentation

**The C standard.** The final public draft of C11 is WG14 document N1570, available from `www.open-std.org/jtc1/sc22/wg14`. Read 6.3.1.1 (integer promotions), 6.3.1.8 (usual arithmetic conversions), 6.4.4.1 (types of integer constants: the table there explains why `0x80000000` and `2147483648` have different types), 6.5.7 (shifts) and 6.7.2.1 (bit-fields). Annex J lists undefined and implementation-defined behaviour and is the fastest index.

**Your compiler.** In the GCC manual, "C Implementation-Defined Behavior", section "Integers", states what GCC does for right shifts of negative values and for out-of-range signed conversions. "Other Built-in Functions" lists `__builtin_clz` and friends with their undefined inputs.

**The microcontroller.** In RM0390 (STM32F446 reference manual), the introductory section on documentation conventions lists the register abbreviations (`rw`, `r`, `w`, `rc_w1`, `rc_w0`). Then each peripheral chapter ends with a register section giving, per register, the address offset, reset value, a 32-column bit diagram with access types under each bit, and a description of each field. Read them in that order. PM0214 (Cortex-M4 programming manual) covers bit-banding and the instructions `UBFX`, `BFI`, `CLZ`, `RBIT` and `REV`.

**The header.** Open `third_party/cmsis/device-stm32f4/stm32f446xx.h` and search for `GPIO_MODER_MODER5`. The comment beside each `_Msk` gives its value, which you can compare with the manual's bit diagram.

**A protocol.** Look for the bit-numbering convention first. RFC diagrams (see RFC 791, section 3.1) number bit 0 as the **most** significant, the opposite of chip datasheets.

## Practical lab

In [lab.md](lab.md) you implement, against a fixed header and tests that fail on the skeleton, a set of bit utilities, a table-driven register-field packer with range and overlap checking, the value computation for a register with write-1-to-clear flags, and an MSB-first bit writer. Plan for two to three hours. The starter is in `lab/`; do not look in `solutions/lab/` until your version passes.

## Exercises

[exercises.md](exercises.md) has twelve exercises, from hand conversion to designing a six-byte record. Worked solutions are kept separately in `solutions/`.

## Knowledge check

Take [quiz.yaml](quiz.yaml), for example with `eng quiz tb-1-06-bit-manipulation`. Review the deck in `flashcards.yaml` over the following weeks.

## Interview questions

1. How do you set, clear, toggle and test a bit, and what is wrong with `if (reg & mask == 0)`?
2. `uint8_t x = 0x80; uint32_t y = x << 24;`: what can go wrong?
3. Count the set bits in a 32-bit word. Give more than one method and compare them.
4. How do you test for a power of two and round an address up to an alignment?
5. Write a function that replaces a field in a register. What can still go wrong on real hardware?
6. A sensor returns a 12-bit two's complement reading in two bytes. Convert it to a C integer.
7. Why would you not describe a network packet with a struct of bit-fields?
8. How does a CRC work, and why prefer it to a checksum?
9. Implement a fixed-size block allocator's free map. What does it cost?

Model answers are in `interview.yaml`.

## Summary

- Hex maps to nibbles; regroup nibbles into field widths when reading registers.
- Two's complement gives the top bit weight $-2^{N-1}$; widening sign-extends signed sources and zero-extends unsigned ones.
- Shifts by a negative amount or by at least the promoted width are undefined, as are overflowing or negative signed left shifts. Right shift of a negative value is implementation-defined.
- Narrow operands become `int` before any operator. Cast before shifting, and truncate after `~`.
- Use unsigned constants as wide as the target word; parenthesise bitwise expressions.
- A field write is clear-then-set, computed once and stored once; know each register's access types, and remember read-modify-write is not atomic.
- `x & (x - 1)` removes the lowest one, `x & -x` isolates it, and power-of-two sizes turn division into masking.
- Serialise with shifts, not with bit-fields or overlaid structs.
- Fixed point is integer arithmetic with a scale you must track, round and saturate.
- A CRC is long division with XOR; all its parameters are part of the protocol.

## References

- ISO/IEC 9899:2011 (C11), public draft N1570, sections 6.3.1, 6.4.4.1, 6.5.7, 6.7.2.1 and Annex J. `www.open-std.org/jtc1/sc22/wg14`
- Using the GNU Compiler Collection, "C Implementation-Defined Behavior" and "Other Built-in Functions". `gcc.gnu.org/onlinedocs`
- ST, RM0390, STM32F446xx reference manual: documentation conventions, GPIO, EXTI and timer register descriptions.
- ST, PM0214, STM32 Cortex-M4 programming manual.
- CMSIS headers `stm32f446xx.h`, `stm32f4xx.h`, `core_cm4.h`, vendored in `third_party/cmsis/`.
- RFC 791, *Internet Protocol*, `rfc-editor.org/rfc/rfc791`; RFC 1071, *Computing the Internet Checksum*, `rfc-editor.org/rfc/rfc1071`.
- Bryant and O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed., chapter 2, "Representing and Manipulating Information".
- Kernighan and Ritchie, *The C Programming Language*, 2nd ed., section 2.9, "Bitwise Operators".
- Henry S. Warren, *Hacker's Delight* (book of bit-level algorithms).
