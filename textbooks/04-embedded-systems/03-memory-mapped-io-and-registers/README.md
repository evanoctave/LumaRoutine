---
id: tb-4-03-memory-mapped-io-and-registers
title: Memory-mapped I/O and registers
type: chapter
domain: embedded
tags: [mmio, registers, volatile, cmsis, access-types, read-modify-write, bit-banding, clock-gating, stm32f4, host-testing]
difficulty: 3
status: draft
prerequisites: [tb-1-05-structs-unions-layout-endianness, tb-1-06-bit-manipulation, tb-1-08-preprocessor-linkage-and-qualifiers, tb-4-01-microcontroller-architecture, tb-4-02-bare-metal-programming-and-startup]
next: [tb-4-04-gpio, tb-4-05-interrupts-and-exceptions]
verified: "Host examples, lab reference solution and solution sources built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror, also -fsanitize=address,undefined) on Linux x86-64 and run; regprobe built with arm-none-eabi-gcc 13.2.1 and run under QEMU 8.2.2 -M netduinoplus2 (STM32F405 model); lab skeleton confirmed to fail its tests. Not built on macOS here. Nothing run on physical hardware; RM0390 was not available offline, so its statements are cited by section name from memory and the register facts were checked against the vendored CMSIS headers."
updated: 2026-12-22
---

# 4.03 — Memory-mapped I/O and registers

> **Why this matters**
> Every driver you will ever write is, at the bottom, a sequence of loads and stores to
> addresses where there is no memory, only hardware that reacts. The rules of that hardware
> are not the rules of variables: a read can destroy information, a write of 1 can clear a
> bit, and `x |= 1` can silently undo what an interrupt handler did a microsecond earlier.
> Engineers who know these rules write a UART driver in an afternoon; engineers who do not
> spend the week looking for a bug that appears once per hour and only in the release build.

## Learning objectives

After this chapter you can:

- Explain, in terms of flip-flops, an address decoder and bus strobes, what a peripheral
  register is and why reads and writes can have side effects.
- Compute the address of any STM32F446 register from `stm32f446xx.h` and write a correct
  `volatile`-qualified access of the right width.
- State what `volatile` guarantees, show in assembly what the optimiser does without it, and
  tell a pointer to volatile from a volatile pointer.
- Read the access type of each bit in a register description (`rw`, `r`, `w`, `rc_w1`,
  `rc_w0`, `rs`, `t`, reserved) and choose the write idiom that is safe for it.
- Identify a read-modify-write race with an interrupt and remove it with a set/reset
  register, bit-banding or a critical section, knowing the limits of each.
- Change a multi-bit field by clear-then-set, as a macro and as a `static inline` function,
  with compile-time checks for offsets and constants.
- Explain why a peripheral ignores writes until its RCC enable bit is set, and the dummy read.
- Structure register code so that it runs against a fake register block on your laptop, and
  write tests that assert on the bus traffic a function produces.

## Prerequisites and where this leads

You need bit operators and masks from
[1.06 Bit manipulation](../../01-c-programming/06-bit-manipulation/README.md), the meaning of
qualifiers from
[1.08 The preprocessor, linkage and qualifiers](../../01-c-programming/08-preprocessor-linkage-and-qualifiers/README.md),
struct layout from
[1.05 Structs, unions, layout and endianness](../../01-c-programming/05-structs-unions-layout-endianness/README.md),
the bus and memory map picture from
[4.01 Microcontroller architecture](../01-microcontroller-architecture/README.md) and the
startup code from
[4.02 Bare-metal programming and startup](../02-bare-metal-programming-and-startup/README.md).
The examples run on the QEMU kit described in
[firmware-labs/common/qemu-stm32f4](../../../firmware-labs/common/qemu-stm32f4/README.md).

This chapter is the grammar for the rest of Part 4. [4.04 GPIO](../04-gpio/README.md) is its
first full application, [4.05 Interrupts and exceptions](../05-interrupts-and-exceptions/README.md)
explains the preemption that makes section 5 necessary, [4.10 UART](../10-uart/README.md) turns
the USART registers used here into a driver, and
[4.21 Hardware abstraction layers and driver design](../21-hal-and-driver-design/README.md) and
[4.23 Firmware testing](../23-firmware-testing/README.md) build on the testing seam of
section 9.

## 1. What a register is: flip-flops behind an address decoder

A Cortex-M4 can do exactly two things to the world outside its own core registers: load from
an address and store to an address. There are no I/O instructions. The 4 GiB address space is
divided into regions, and only some of them contain memory. In the region starting at
`0x40000000` the addresses lead to peripherals. That arrangement is **memory-mapped I/O**:
the storage elements through which software controls a peripheral are given addresses, and
the ordinary load and store instructions reach them.

What sits at such an address is not a memory cell. A peripheral register is a row of D
flip-flops (at most 32 on this bus) together with three pieces of logic:

1. An **address decoder**. The upper address bits select the peripheral, the lower bits
   select one register inside it.
2. A **write enable**. When the bus performs a write and the decoder selects this register,
   the flip-flops capture the write-data lines on the next clock edge.
3. A **read multiplexer**. When the bus performs a read, the selected source is driven onto
   the read-data lines.

```mermaid
flowchart LR
    CPU["Cortex-M4 core<br/>load / store"] -->|"address, write data,<br/>direction, size"| AHB["AHB bus matrix"]
    AHB --> GPIOA["GPIOA, RCC, ...<br/>(AHB1, 0x4002 0000)"]
    AHB --> BR["AHB-to-APB1 bridge<br/>(0x4000 0000)"]
    BR -->|"PADDR, PWDATA,<br/>PWRITE, PSEL, PENABLE"| DEC["USART2 decoder<br/>PADDR 0x00..0x18"]
    DEC -->|"write strobe 0x0C"| CR1["CR1 flip-flops<br/>(configuration)"]
    DEC -->|"write strobe 0x04"| TDR["transmit data reg<br/>starts a frame"]
    DEC -->|"read strobe 0x04"| RDR["receive data reg<br/>read clears RXNE"]
    HW["USART state machines"] -->|"set / clear"| SR["SR flag flip-flops"]
    CR1 --> HW
    CR1 & SR & RDR --> MUX["read multiplexer"] -->|PRDATA| BR
```

A write on the APB bus (the bus behind the bridge, where USART2 lives) takes two clock cycles.
The diagram is simplified from the AMBA APB protocol and shows a transfer without wait states:

```
            setup    access
          |<------>|<------>|
PCLK    __/‾‾‾\___/‾‾‾\___/‾‾‾\___
PADDR   ==X      0x0C       X=====     which register (offset inside USART2)
PWRITE  __/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\_____     1 = write
PSEL    __/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\_____     the bridge decoded "USART2"
PENABLE ___________/‾‾‾‾‾‾‾‾\_____     second cycle of the transfer
PWDATA  ==X     0x0000200C  X=====     value from the store instruction
                            ^
                            CR1 flip-flops capture PWDATA on this rising edge
```

Three consequences follow from the fact that the read path and the write path are separate
pieces of logic, and they are the subject of this whole chapter:

- **A write strobe is a signal, and hardware may use it for anything.** Writing `USART_DR`
  does not merely store a byte: it loads the transmit register and starts a frame on the pin.
  Writing 1 to a bit of `GPIOx_BSRR` sets a flip-flop in a *different* register (`ODR`);
  `BSRR` itself stores nothing.
- **A read strobe is a signal too.** Reading `USART_DR` hands over the received byte and
  clears the `RXNE` flag. Reading the SysTick control register clears its `COUNTFLAG` bit.
- **What you read need not be what you wrote.** `USART_DR` is two registers at one address:
  writes go to the transmit register, reads come from the receive register. Status bits are
  driven by state machines, not by your writes. Reserved bits are often not flip-flops at all
  and read as a constant.

A register is therefore an interface to a circuit, not a variable. Treating it as a variable
is the root of every mistake listed later.

**Finding the address.** The device header encodes the memory map as base addresses plus
offsets. From `third_party/cmsis/device-stm32f4/stm32f446xx.h`:

| Symbol | Definition in the header | Value |
|---|---|---|
| `PERIPH_BASE` | `0x40000000UL` | `0x4000 0000` |
| `APB1PERIPH_BASE` | `PERIPH_BASE` | `0x4000 0000` |
| `APB2PERIPH_BASE` | `PERIPH_BASE + 0x00010000UL` | `0x4001 0000` |
| `AHB1PERIPH_BASE` | `PERIPH_BASE + 0x00020000UL` | `0x4002 0000` |
| `USART2_BASE` | `APB1PERIPH_BASE + 0x4400UL` | `0x4000 4400` |
| `GPIOA_BASE` | `AHB1PERIPH_BASE + 0x0000UL` | `0x4002 0000` |
| `RCC_BASE` | `AHB1PERIPH_BASE + 0x3800UL` | `0x4002 3800` |

`USART2`'s control register 1 has offset `0x0C` inside the USART block, so its address is
$\texttt{0x40000000} + \texttt{0x4400} + \texttt{0x0C} = \texttt{0x4000440C}$. The name of the
base tells you the bus, and the bus tells you which RCC enable register gates the peripheral
(section 7).

## 2. Reaching a register from C: `volatile`, width and pointers

C has no syntax for "the hardware at address X". The language gives you a conversion from an
integer to a pointer, whose result is implementation-defined (C11 6.3.2.3 paragraph 5) and on
every Arm compiler means the obvious thing:

```c
#define USART2_SR (*(volatile uint32_t *)0x40004400u)
```

Read it from the inside out: the integer `0x40004400` is converted to "pointer to
`volatile uint32_t`", and the `*` dereferences it, so `USART2_SR` is an lvalue of type
`volatile uint32_t` located at that address. Every part of the type matters.

### Why `volatile` is mandatory

A C compiler does not translate statements; it produces any machine code whose *observable
behaviour* matches the source. For ordinary objects, loads and stores are not observable, so
the optimiser may delete a read whose value it already knows, delete a write that is
overwritten before anyone could read it, and delete a read whose result is unused. Each of
those is correct for memory and fatal for a register.

`asm/bug_missing_volatile.c` contains three pairs of functions that differ only in the
qualifier. `make asm` compiles them for the Cortex-M4 at `-O2`. The polling loop:

```c
/* examples/asm/bug_missing_volatile.c (excerpt) */
void wait_txe_broken(void)
{
    uint32_t *sr = (uint32_t *)USART2_SR_ADDR; /* BUG: not volatile */
    while ((*sr & USART_SR_TXE) == 0u) {
    }
}
```

The compiler output for the broken and the correct version, from the real run (assembler
directives removed; the `@` comments are mine, the instructions are the compiler's):

```
wait_txe_broken:
	mov	r3, #1073758208      @ 0x40004000
	ldr	r3, [r3, #1024]      @ ONE load of SR
	lsls	r3, r3, #24
	bmi	.L1
.L3:
	b	.L3                  @ TXE was 0 once, so "it is 0 forever": spin without reading
.L1:
	bx	lr
wait_txe_ok:
	mov	r2, #1073758208
.L6:
	ldr	r3, [r2, #1024]      @ a load in every iteration
	lsls	r3, r3, #24
	bpl	.L6
	bx	lr
```

The same file shows a two-write pulse collapsing into its last write (`pulse_broken` contains one `str`,
`pulse_ok` two) and a read done for its side effect disappearing entirely
(`dummy_read_broken` is a bare `bx lr`).

The standard's wording is short. C11 6.7.3 says an object of volatile-qualified type "may be
modified in ways unknown to the implementation or have other unknown side effects", and
5.1.2.3 lists as a minimum requirement on every conforming implementation that "accesses to
volatile objects are evaluated strictly according to the rules of the abstract machine". In
practice: **every read and every write you wrote happens, exactly once each, in the order
written.**

What `volatile` does *not* give you is just as important:

- **No atomicity.** `reg |= bit` on a volatile object is still a load, an OR and a store
  (section 5).
- **No order inside one expression.** In `x = USART2->SR + USART2->DR;` the order of the two
  reads is unspecified. When it matters (here it does: the error flags are cleared by reading
  `SR` *and then* `DR`), use two statements.

### Why the access width matters

The type behind the pointer selects the instruction: `uint32_t` compiles to `ldr`/`str`
(32 bits), `uint16_t` to `ldrh`/`strh`, `uint8_t` to `ldrb`/`strb`. The bus carries the size
of the transfer to the peripheral, and a peripheral is designed for particular sizes. RM0390
states the permitted sizes in the first lines of each peripheral's register section; for most
STM32F4 peripherals the answer is "words". A byte-wide write to a word register may update
only part of it or behave in a way the manual does not define. Width is occasionally a
*feature*: the NVIC interrupt priority registers are declared in `core_cm4.h` as
`__IOM uint8_t IP[240U]` precisely so that one interrupt's priority can be written with a
single byte store that cannot disturb its three neighbours in the same word.

### Pointer to volatile, not volatile pointer

Qualifiers bind to what is on their left (or, if nothing is there, on their right). Read
declarations from the name outward:

| Declaration | Meaning | For a register |
|---|---|---|
| `volatile uint32_t *p` | pointer to volatile `uint32_t` | correct |
| `volatile uint32_t *const p` | constant pointer to volatile `uint32_t` | correct, and `p` cannot be re-aimed |
| `uint32_t *volatile p` | volatile pointer to plain `uint32_t` | **wrong**: the pointer variable is volatile, the register is not |
| `const volatile uint32_t *p` | pointer to read-only volatile | correct for a read-only register |

`const volatile` is not a contradiction: `const` means *this code* may not write through the
lvalue, `volatile` means the value can change anyway.

The qualifier is also easy to lose. `uint32_t *q = &USART2->SR;` makes GCC and Clang warn
that the initialisation "discards 'volatile' qualifier". Adding a cast,
`(uint32_t *)&USART2->SR`, silences the warning and keeps the bug: every access through `q`
is optimisable again, and referring to an object defined volatile through a non-volatile
lvalue is undefined behaviour (C11 6.7.3 paragraph 6). When that warning appears, change the
type of the receiving pointer; never add the cast.

## 3. The CMSIS style: struct overlays, base addresses and `_Pos`/`_Msk`

One macro per register does not scale to a chip with thousands of registers and six
identical USARTs. Arm's CMSIS convention, which the Cortex-M vendor headers follow,
describes a peripheral once as a struct and then casts each instance's base address to a
pointer to that struct. These are the real definitions from `stm32f446xx.h`:

```c
/* third_party/cmsis/device-stm32f4/stm32f446xx.h (excerpts) */
typedef struct
{
  __IO uint32_t SR;         /*!< USART Status register,                   Address offset: 0x00 */
  __IO uint32_t DR;         /*!< USART Data register,                     Address offset: 0x04 */
  __IO uint32_t BRR;        /*!< USART Baud rate register,                Address offset: 0x08 */
  __IO uint32_t CR1;        /*!< USART Control register 1,                Address offset: 0x0C */
  __IO uint32_t CR2;        /*!< USART Control register 2,                Address offset: 0x10 */
  __IO uint32_t CR3;        /*!< USART Control register 3,                Address offset: 0x14 */
  __IO uint32_t GTPR;       /*!< USART Guard time and prescaler register, Address offset: 0x18 */
} USART_TypeDef;

#define USART2_BASE           (APB1PERIPH_BASE + 0x4400UL)
#define USART2              ((USART_TypeDef *) USART2_BASE)
```

`USART2->CR1` is then "the `uint32_t` at offset `0x0C` from `0x40004400`": the compiler loads
the base into a register and uses the member offset as the displacement of the load or store.
Nothing is allocated; the struct type is only a map laid over addresses that already exist,
which is why it is called an **overlay**.

The overlay is only correct if the compiler places each member at the offset the manual
gives. With members that are all `uint32_t` there is no padding, so offsets are multiples of
four in declaration order. Where the hardware has a gap, the struct must have one too. The RCC
block shows it:

```c
/* third_party/cmsis/device-stm32f4/stm32f446xx.h (excerpt of RCC_TypeDef) */
  __IO uint32_t AHB3ENR;       /*!< ... Address offset: 0x38 */
  uint32_t      RESERVED2;     /*!< Reserved, 0x3C           */
  __IO uint32_t APB1ENR;       /*!< ... Address offset: 0x40 */
```

Delete `RESERVED2` and every later register silently moves down by four bytes. That class of
error is cheap to make impossible: `_Static_assert(offsetof(RCC_TypeDef, APB1ENR) == 0x40u, "...")`
costs nothing at run time (see `host/test_usart_min.c`).

**The access macros.** `__IO`, `__I` and `__O` come from the core header. In C they are:

```c
/* third_party/cmsis/core/core_cm4.h (excerpt, C branch) */
  #define   __I     volatile const       /*!< Defines 'read only' permissions */
#define     __O     volatile             /*!< Defines 'write only' permissions */
#define     __IO    volatile             /*!< Defines 'read / write' permissions */
```

So `__IO` *is* `volatile`, `__I` adds `const` so the compiler rejects a write, and `__O` is
documentation only (C cannot forbid a read). Do not expect the header to encode the manual's
access types: ST's device header declares every register `__IO`, including the read-only
`GPIOx_IDR`. The header gives you addresses and names; the access type of each bit is in the
reference manual and nowhere else.

**Bit definitions.** For every field the header defines a position, a mask, and an alias:

```c
/* third_party/cmsis/device-stm32f4/stm32f446xx.h (excerpt) */
#define USART_CR2_STOP_Pos            (12U)
#define USART_CR2_STOP_Msk            (0x3UL << USART_CR2_STOP_Pos)             /*!< 0x00003000 */
#define USART_CR2_STOP                USART_CR2_STOP_Msk                       /*!<STOP[1:0] bits (STOP bits) */
```

A field of width $w$ whose least significant bit is at position $p$ has the mask

$$\text{mask} = (2^{w} - 1) \ll p \qquad\text{here: } (2^{2}-1) \ll 12 = \texttt{0x3000}.$$

`_Pos` is what you shift a value by, `_Msk` is what you AND with. The `UL` suffix makes the
constant `unsigned long`, which is 32 bits on the target, so `0x1UL << 31` is well defined
(the same shift on a plain `int` 1 is undefined behaviour).

**Why not C bit-fields?** A struct of bit-fields looks like the perfect description of a
register and is avoided by every major vendor header, for three reasons. The order and
packing of bit-fields are implementation-defined, so the layout is not portable. Every
assignment to a bit-field is a hidden read-modify-write of the containing storage unit,
which is exactly the operation that is unsafe on flag registers (section 4). And the width of
the access the compiler uses for a volatile bit-field is not fixed by the standard. Explicit
masks say what happens on the bus; bit-fields hide it.

**Where overlays stop being safe.** An overlay reads memory in the CPU's own byte order and
requires the address to be aligned for the struct. Peripheral registers satisfy both by
construction: they are defined in the CPU's (little-endian) byte order at word-aligned
addresses. A packet from a wire satisfies neither. `host/overlay_endian.c` copies an 8-byte
big-endian header into a struct; real output on a little-endian host:

```
this CPU stores 0x11223344 with byte 0x44 at the lowest address: little-endian
overlay : length=0x02010000 type=0x0300 flags=0x0180
shifts  : length=0x00000102 type=0x0003 flags=0x8001
```

And `make ub-demo` overlays a struct at an odd address, which the sanitizer reports
(the address differs from run to run):

```
host/bug_unaligned_overlay.c:27:42: runtime error: member access within misaligned address 0x55ff7f323071 for type 'const struct record', which requires 4 byte alignment
```

Use overlays for registers; use shifts or `memcpy` for data formats.

## 4. Access types: what a write actually does to each bit

A reference manual annotates every bit of every register with an access type. RM0390 defines
its abbreviations in the section "List of abbreviations for registers". The ones you meet
constantly:

| Abbreviation | Name | Software write of 1 | Software write of 0 | STM32F446 example |
|---|---|---|---|---|
| `rw` | read/write | bit becomes 1 | bit becomes 0 | `USART_CR1.UE` |
| `r` | read-only | no effect | no effect | `USART_SR.TXE`, `GPIOx_IDR` |
| `w` | write-only | action; reads return 0 | usually no effect | `GPIOx_BSRR` |
| `rc_w1` | read / clear by writing 1 | **clears** the bit | no effect | `EXTI_PR` |
| `rc_w0` | read / clear by writing 0 | no effect | **clears** the bit | `USART_SR.TC`, `TIMx_SR` |
| `rs` | read / set | sets the bit | no effect | `FLASH_CR.STRT` |
| `t` | toggle | inverts the bit | no effect | USB endpoint registers of other STM32 families |
| `Res.` | reserved | keep at reset value | keep at reset value | bits 31:10 of `USART_SR` |

The manual's list also contains `rc_r` (cleared by reading) and `rt_w` (read-only, a write
triggers an event). For a register whose current value is $R$ and a written value $W$, with
$M_x$ the mask of the bits of type $x$, the value after the write is, bit by bit:

$$
\begin{aligned}
\text{rw:}\quad & R' = W &\qquad \text{rc\_w1:}\quad & R' = R \wedge \lnot W \\
\text{rc\_w0:}\quad & R' = R \wedge W &\qquad \text{rs:}\quad & R' = R \vee W \\
\text{t:}\quad & R' = R \oplus W &\qquad \text{r, Res.:}\quad & R' = R
\end{aligned}
$$

These six lines are the whole behaviour of `reg_io_trace_write()` in the host model:

```c
/* examples/host/fake_bus.c (excerpt) */
    next = (next & ~a->rw) | (value & a->rw); /* rw:    take the written bit      */
    next &= ~(value & a->rc_w1);              /* rc_w1: a written 1 clears        */
    next &= ~(~value & a->rc_w0);             /* rc_w0: a written 0 clears        */
    next |= (value & a->rs);                  /* rs:    a written 1 sets          */
    next ^= (value & a->toggle);              /* t:     a written 1 inverts       */
```

### Why flags are write-1-to-clear

A status flag is set by hardware at a moment software does not control. If the only way to
clear a flag were to write a new value for the whole register, software would have to read
the register, compute the new value and write it back, and any flag that hardware set in
between would be wiped out by the stale value. With `rc_w1`, the write *names* the flags to
clear, and a 0 means "I am not talking about this bit". No read is needed, so there is
nothing that can go stale. The idiom is one assignment:

```c
EXTI->PR = EXTI_PR_PR13;      /* clear the pending flag of line 13, and only that */
```

### The `|=` bug

The reflex from `rw` registers is `|=`. On an `rc_w1` register it is a bug. Suppose lines 0
and 13 are both pending, so `EXTI->PR` reads `0x00002001`:

```c
EXTI->PR |= EXTI_PR_PR13;     /* WRONG */
```

The statement reads `0x00002001`, ORs in `0x00002000` (no change) and writes `0x00002001`.
Both bits are written as 1, so **both** flags are cleared, and the event on line 0 is lost
without a trace. The host model reproduces this exactly:

```c
/* examples/host/test_usart_min.c (excerpt) */
    exti.PR = EXTI_PR_PR0 | EXTI_PR_PR13;      /* two events pending */
    reg_set_bits(&exti.PR, EXTI_PR_PR13);      /* the classic bug: EXTI->PR |= EXTI_PR_PR13 */
    EXPECT_EQ_UINT(0u, exti.PR);               /* line 0's event was destroyed too */
```

### `rc_w0` and mixed registers

For `rc_w0` the neutral value is 1, so the safe write has 0 in the flag to clear and 1
everywhere else: `USART2->SR = ~USART_SR_TC;`. The tempting `USART2->SR &= ~USART_SR_TC;` is a
read-modify-write with a different failure: if `RXNE` is 0 when `SR` is read and a byte
arrives before the write, the write carries a 0 for `RXNE` and clears it, and the received
byte is never noticed.

Many registers mix types, and each bit must be considered separately. `USART_SR` holds
read-only flags and `rc_w0` flags. The receive FIFO register of the CAN peripheral,
`CAN_RF0R`, holds a read-only counter `FMP0`, two `rc_w1` flags `FULL0` and `FOVR0`, and an
`rs` command bit `RFOM0`. The innocent-looking `CAN1->RF0R |= CAN_RF0R_RFOM0;` releases the
mailbox *and* clears a pending overrun flag before the code that should have counted it ever
sees it. The correct statement is `CAN1->RF0R = CAN_RF0R_RFOM0;`.

### Reserved bits

Manuals say reserved bits "must be kept at reset value". The reason is not politeness. A
reserved bit may be a real flip-flop used for factory test, or a feature in the next
revision of the chip, or in the larger family member that shares the peripheral. Code that
writes 1 into it works today and misbehaves on the pin-compatible upgrade. Two habits follow:
modify configuration registers by read-modify-write so that unknown bits are written back as
read, and when you write a whole register, write 0 (the usual reset value) to the bits you do
not own.

One wrinkle shows how differently the rule is read in practice. ST's own HAL clears a USART
flag with `SR = ~flag` (macro `__HAL_UART_CLEAR_FLAG`, as I recall it), which writes 1 into
the reserved bits 31:10. The strict alternative writes 1
only into the other `rc_w0` flags: `SR = (CTS | LBD | TC | RXNE) & ~flag`. The lab requires
the strict form. The worked example prints what QEMU does with both.

## 5. Read-modify-write is three operations, not one

`USART2->CR1 |= USART_CR1_TCIE;` is one C statement and at least three instructions. The
machine code of a field update from the worked example, pasted from `make -C qemu show-code`:

```
08000614 <usart_min_set_stop_bits>:
 8000614:	ldr	r3, [r0, #16]
 8000616:	lsls	r1, r1, #12
 8000618:	and.w	r1, r1, #12288	@ 0x3000
 800061c:	bic.w	r3, r3, #12288	@ 0x3000
 8000620:	orrs	r1, r3
 8000622:	str	r1, [r0, #16]
 8000624:	bx	lr
```

The `ldr` at `8000614` is the **read** of `CR2`, the three instructions that follow **modify**
a copy held in CPU registers, and the `str` at `8000622` is the **write**.

An interrupt can be taken between any two instructions. If the handler modifies the same
register, its change lands between the read and the write, and the write then stores a value
computed from the old copy:

```mermaid
sequenceDiagram
    participant M as main loop
    participant R as USART2->CR1
    participant I as interrupt handler
    M->>R: read (0x2008)
    Note over M: copy in r3 = 0x2008
    I-->>R: read (0x2008)
    I-->>R: write 0x2028 (sets RXNEIE)
    Note over M: copy OR TCIE = 0x2048 (stale)
    M->>R: write 0x2048
    Note over R: RXNEIE is gone, reception never resumes
```

This is the **lost update**. It needs three ingredients: the same register (not the same
bit), modified from two contexts, one of which can preempt the other (main loop and handler,
low-priority and high-priority handler, two RTOS tasks). Volatile does not help and the bug is
invisible in testing because the window is tiny. A rough model: if the main context performs
$f_m$ read-modify-writes per second, the other context $f_i$ per second, independently, and
the vulnerable window is $t_w$, the expected number of corruptions per second is

$$\lambda \approx f_m \, f_i \, t_w .$$

With a window of about three clock cycles at 16 MHz, $t_w \approx 190\ \text{ns}$. At
$f_m = f_i = 1000\ \text{s}^{-1}$, $\lambda \approx 0.19\ \text{s}^{-1}$: a failure every five
seconds, found on day one. At $f_m = 10$ and $f_i = 100$, $\lambda \approx 1.9\times10^{-4}$:
one failure every hour and a half, found by a customer.

There are four ways out, in order of preference.

**1. A register designed for it.** Where the chip designers expected shared updates they
provided write-only set and clear registers, in which a 1 acts on a bit and a 0 does nothing.
`GPIOx_BSRR` is the model: bits 15:0 set the corresponding output, bits 31:16 reset it, and
the write changes only the named pins. `GPIOA->BSRR = GPIO_BSRR_BS5;` is one store
instruction, and one store cannot be torn by an interrupt. The NVIC enable registers
(`ISER`/`ICER`) and pending registers work the same way. Use these whenever they exist.

**2. Bit-banding (Cortex-M3/M4).** The processor aliases each *bit* of the first megabyte of
the SRAM and peripheral regions to a whole *word* in a second region. Writing 0 or 1 to the
alias word changes one bit. The alias address is

$$\text{alias} = \text{alias\_base} + 32 \cdot \text{byte\_offset} + 4 \cdot \text{bit}$$

with alias base `0x42000000` for peripherals (`PERIPH_BB_BASE` in the header) and
`0x22000000` for SRAM. For bit 5 of `GPIOA->ODR` at `0x40020014`: byte offset `0x20014`,
$32 \cdot \texttt{0x20014} = \texttt{0x400280}$, $4 \cdot 5 = \texttt{0x14}$, alias
`0x42400294`. The store to the alias is turned by the bus interface into a read-modify-write
of the real word that no interrupt can split, so it is atomic for the CPU. Two limits. It is
*still a read-modify-write of the register*: on `EXTI_PR` a bit-band write of 1 reads the
other pending bits as 1 and writes them back, clearing all of them, and on an `rc_w0` register
it can clear a flag that hardware sets during the operation. And it is an optional feature of
ARMv7-M implementations: the Cortex-M7 and the ARMv8-M cores (M23, M33) do not have it, and
the ARMv6-M cores (M0, M0+) do not have it as a core feature, so code using it does not port.

**3. A critical section.** Mask interrupts, do the read-modify-write, restore the previous
mask. On Cortex-M the mask is `PRIMASK`:

```c
uint32_t primask = __get_PRIMASK();   /* CMSIS, cmsis_gcc.h */
__disable_irq();
USART2->CR1 |= USART_CR1_TCIE;
__set_PRIMASK(primask);               /* restore, do not blindly enable */
```

Restoring the saved value instead of calling `__enable_irq()` keeps the code correct when it
is called with interrupts already masked. The cost is interrupt latency for the duration of
the section, here a handful of cycles. A request that arrives inside is held pending and
served immediately afterwards; nothing is lost.

**4. Exclusive access.** `stm32f4xx.h` also provides `ATOMIC_SET_BIT`, `ATOMIC_CLEAR_BIT` and
`ATOMIC_MODIFY_REG`, built on the `LDREX`/`STREX` instruction pair: the store only succeeds if
no exception intervened since the load, otherwise the loop retries. It does not mask
interrupts at all. It suits plain `rw` registers; think twice before using a retry loop on a
register where a read has side effects.

Before any of these, ask whether the sharing is necessary: if every write to `CR1` happens in
one context, there is no race to fix.

```mermaid
flowchart TD
    A["Change bits in a register"] --> B{"Any rc_w1, rc_w0, rs or t<br/>bits in this register?"}
    B -- yes --> C["Single write that names only<br/>the bits you mean. No read."]
    B -- no --> D{"Dedicated set/clear register?<br/>(BSRR, ISER/ICER)"}
    D -- yes --> E["One write to the set or clear register"]
    D -- no --> F{"Register also written from<br/>a context that can preempt?"}
    F -- no --> G["Plain read-modify-write"]
    F -- yes --> H["Critical section around the<br/>read-modify-write<br/>(or bit-band / LDREX-STREX for rw bits)"]
```

## 6. Field manipulation idioms

Setting one bit is `reg |= bit`. A multi-bit field cannot be set with OR alone, because OR
can only turn bits on. Suppose `CR2` holds `0x00007000` (LIN mode on, STOP = `11`) and you want
STOP = `10`. `CR2 |= 2 << 12` leaves STOP at `11`. The field must be cleared first:

$$R' = (R \wedge \lnot\text{mask}) \vee \big((v \ll p) \wedge \text{mask}\big)$$

$$(\texttt{0x7000} \wedge \lnot\texttt{0x3000}) \vee (2 \ll 12) = \texttt{0x4000} \vee \texttt{0x2000} = \texttt{0x6000}.$$

Do the clear and the set on a local copy and write once. Two separate statements
(`reg &= ~mask; reg |= value;`) are two read-modify-writes, and between them the peripheral
runs with the field at zero, which may be a valid and unwanted configuration.

ST's header packages the idiom as a macro:

```c
/* third_party/cmsis/device-stm32f4/stm32f4xx.h */
#define MODIFY_REG(REG, CLEARMASK, SETMASK)  WRITE_REG((REG), (((READ_REG(REG)) & (~(CLEARMASK))) | (SETMASK)))
```

It works, with the usual macro caveats: `REG` appears twice in the expansion, so an argument
with a side effect is evaluated twice, and nothing checks the argument types. A
`static inline` function has neither problem and compiles to the same instructions (the
listing in section 5 *is* an inlined function):

```c
/* examples/reg_io.h (excerpt) */
static inline void reg_modify(volatile uint32_t *reg, uint32_t clear_mask, uint32_t set_mask)
{
    reg_write(reg, (reg_read(reg) & ~clear_mask) | set_mask);
}
```

Macros remain the right tool where token pasting is the point. `REG_FIELD_PREP(USART_CR2_STOP, v)`
in `reg_io.h` builds `USART_CR2_STOP_Pos` and `USART_CR2_STOP_Msk` from one name, so position
and mask cannot be mismatched.

**Compile-time checks.** Three are worth their few lines:

- Layout: `_Static_assert(offsetof(T, member) == offset, "...")` for hand-written structs.
- Constants: `REG_FIELD_CONST(USART_CR2_STOP, 4)` in `reg_io.h` wraps a `_Static_assert` in a
  `sizeof` so that a constant too wide for its field stops the build ("constant does not fit
  in field USART_CR2_STOP").
- Types: making helpers functions means a `uint16_t *` passed where a `uint32_t *` is expected
  is a compile error, not a wrong-width access.

**Integer traps.** `1 << 31` shifts into the sign bit of an `int`: write `1u << 31`. `~mask`
has the type of `mask` after promotion: the CMSIS masks are `unsigned long`, which is 64 bits
wide on a 64-bit Linux or macOS host, so `~USART_SR_TC` is `0xFFFFFFFFFFFFFFBF` there and does
not fit a `uint32_t` parameter (GCC rejects it under `-Werror`). `reg_clear_flags_w0()`
therefore takes the flags as a `uint32_t` and inverts inside the function. The same promotion
rule makes `~` of a `uint16_t` an `int`; for 16-bit registers cast the result back.

## 7. Clock gating: why a peripheral ignores you until RCC says so

Out of reset almost every peripheral on an STM32 has no clock. A flip-flop without a clock
cannot capture anything, so writes to the peripheral's registers are not stored, and reads
typically return zero. Nothing faults; the code runs to completion and the peripheral does nothing.
The clock of each peripheral is switched by one bit in an RCC enable register named after the
bus the peripheral sits on: `RCC_APB1ENR.USART2EN` (bit 17) for USART2, `RCC_AHB1ENR.GPIOAEN`
(bit 0) for GPIOA. Gating exists to save power: an unclocked block does not toggle and
therefore draws almost no dynamic current.

The first line of every driver's initialisation is therefore the clock enable, and the
symptom of forgetting it is unmistakable once you know it: in the debugger every register of
the peripheral reads `0x00000000` and refuses to change.

**The dummy read.** The enable bit takes effect a few bus clock cycles after the write.
ST documents this for the STM32F4 in its errata sheets under the heading "Delay after an RCC
peripheral clock enabling" (two AHB cycles for an AHB peripheral, slightly more for an APB
peripheral; check the errata sheet of your exact device, I could not verify the F446 document
number offline). An access to the peripheral in the instruction immediately after the enable
can therefore still be ignored. The remedy in the errata and in ST's HAL
(`__HAL_RCC_..._CLK_ENABLE()` macros) is to read the enable register back:

```c
/* examples/usart_min.c (excerpt) */
void usart_min_clock_on(RCC_TypeDef *rcc)
{
    reg_set_bits(&rcc->APB1ENR, RCC_APB1ENR_USART2EN);
    (void)reg_read(&rcc->APB1ENR);   /* dummy read: one more bus transaction first */
}
```

The read is useless as data and necessary as a delay, and it survives optimisation only
because the object is volatile (compare `dummy_read_broken` in section 2). QEMU does not model
RCC at all (reads return 0, writes are ignored), so this behaviour is demonstrated on the
host model: `fb_clock_gate()` in `host/fake_bus.c` makes a fake block ignore writes until an
enable bit is set.

## 8. From a reference-manual register description to code

A register description in RM0390 always has the same four parts. For USART control
register 2 they are:

1. **Heading and address offset**: "Control register 2 (USART_CR2)", address offset `0x10`.
   The offset is relative to the base of the peripheral instance.
2. **Reset value**: `0x0000 0000`. This is what the register contains before your code runs,
   and what reserved bits should keep.
3. **Bit table**: two rows of sixteen cells, bits 31..16 and 15..0, each with a field name and
   the access type printed underneath. Reconstructed from the positions in the CMSIS header:

   ```
   bit   15    14    13 12   11     10    9     8     7     6      5     4    3..0
        Res. LINEN STOP[1:0] CLKEN CPOL  CPHA  LBCL  Res.  LBDIE  LBDL  Res. ADD[3:0]
   ```

4. **Bit descriptions**: one paragraph per field with the encoding. For STOP: `00` = 1 stop
   bit, `01` = 0.5, `10` = 2, `11` = 1.5.

Turning that into code is mechanical, and each step has a cross-check against the header:

| Manual | Code | Cross-check |
|---|---|---|
| offset `0x10` | member `CR2` of `USART_TypeDef` | header comment "Address offset: 0x10"; `offsetof` |
| STOP at bits 13:12 | `USART_CR2_STOP_Pos` 12, `_Msk` `0x3000` | grep the header |
| encodings | an `enum` in *your* code (the header has none) | the bit description |
| access type `rw` | read-modify-write is allowed | the cell under the bit name |
| reset value | expected value in your first test | `reg_read` right after reset |

The result is `usart_min_set_stop_bits()`:

```c
/* examples/usart_min.c (excerpt) */
void usart_min_set_stop_bits(USART_TypeDef *u, enum usart_min_stop stop)
{
    /* Clear the whole field, then OR in the new value: one read and one write. */
    reg_modify(&u->CR2, USART_CR2_STOP, REG_FIELD_PREP(USART_CR2_STOP, stop));
}
```

When the manual and the header disagree, one of them has an erratum. Check the errata sheet
and the revision history at the end of the manual before believing either.

## 9. Designing register code that runs on your laptop

The line `USART2->CR1 |= USART_CR1_UE;` cannot run on a PC: the address `0x4000440C` is not
mapped there. But nothing in the *logic* of a driver depends on that address. Pass the
register block in as a parameter,

```c
void usart_min_start(USART_TypeDef *u, uint32_t brr);
```

and the target calls `usart_min_start(USART2, 0x8B)` while a test calls it with the address
of an ordinary `USART_TypeDef` variable. This is dependency injection in its smallest form,
and it also makes the driver work for all six USARTs for free.

A plain struct in RAM (a **fake register block**) supports *state-based* tests: preset the
registers, call the function, compare the registers. That already catches wrong masks, wrong
fields and clobbered neighbours. It cannot catch what RAM does not do: a fake `SR` does not
clear on write-0, and the test cannot tell one write from a read-modify-write.

For that, route every access through two functions. `reg_io.h` does:

```c
/* examples/reg_io.h (excerpt) */
static inline uint32_t reg_read(const volatile uint32_t *reg)
{
#ifdef REG_IO_TRACE
    return reg_io_trace_read(reg);
#else
    return *reg;
#endif
}
```

On the target the function is one `ldr`. On the host, built with `-DREG_IO_TRACE`, each access
goes to `host/fake_bus.c`, which **records** it and applies the access types of section 4.
Tests can then assert on the bus traffic itself (*interaction-based* tests): "exactly one
write to `SR`, no read". That is the property that distinguishes a correct flag clear from a
racy one, and no amount of staring at final register values can check it.

The vendor header works on the host as well. It needs only the `__IO` macros from the core
header, so the host build puts `host/core_cm4.h`, a ten-line stand-in, ahead of the real one
on the include path and compiles `stm32f446xx.h` unchanged. The tests use the same struct
types and bit names as the firmware.

Know what a fake proves. It proves that your code does what *you* believe the manual says.
If the belief is wrong, model and driver are wrong together and the tests pass. An emulator
has the same limit with a different author, as the worked example shows.

## Worked example

The example is a register-access layer (`reg_io.h`), five USART register operations built on
it (`usart_min.c`, deliberately not a driver), and two harnesses that run the *same* source:
host tests against fake register blocks, and `regprobe` on the emulated STM32F405 in QEMU.

```
examples/
  reg_io.h  bitband.h          access layer, bit-band address arithmetic
  usart_min.h  usart_min.c     code under test (target and host)
  host/core_cm4.h              host stand-in for the core header
  host/fake_bus.[ch]           recording bus model with access types and a clock gate
  host/test_usart_min.c        11 host tests
  host/overlay_endian.c        endianness demo        host/bug_unaligned_overlay.c  UB demo
  asm/bug_missing_volatile.c   compile-only demo for section 2
  qemu/main.c  qemu/Makefile   regprobe, built with firmware-labs/common/qemu-stm32f4
```

**Step 1: host tests.** `make host-test` (output pasted from the run on Linux x86-64, gcc 13.3):

```
[   ok   ] start_sets_ue_and_te_and_keeps_the_rest_of_cr1
[   ok   ] set_stop_bits_replaces_the_whole_field_and_nothing_else
[   ok   ] field_macros_shift_mask_and_extract
[   ok   ] start_is_one_write_of_brr_then_a_read_modify_write_of_cr1
[   ok   ] clear_tc_is_a_single_write_that_leaves_rxne_alone
[   ok   ] putc_reads_sr_once_then_writes_dr_when_txe_is_set
[   ok   ] putc_gives_up_without_writing_dr_when_txe_never_comes
[   ok   ] model_rmw_on_an_rc_w1_register_clears_every_pending_flag
[   ok   ] model_read_to_clear_bit_is_consumed_by_the_first_read
[   ok   ] model_unclocked_peripheral_ignores_writes_until_the_enable_bit_is_set
[   ok   ] bitband_alias_addresses_match_the_hand_calculation
11 tests, 41 checks, 0 failed checks, 0 failed tests
```

The test that matters most for this chapter checks traffic, not state:

```c
/* examples/host/test_usart_min.c (excerpt) */
    usart.SR = USART_SR_TXE | USART_SR_TC | USART_SR_RXNE; /* a byte arrived as well */

    usart_min_clear_tc(&usart);

    EXPECT_EQ_UINT(USART_SR_TXE | USART_SR_RXNE, usart.SR);
    EXPECT_EQ_UINT(0u, fb_reads_of(&usart.SR)); /* no read: not a read-modify-write */
    ASSERT_EQ_UINT(1u, fb_writes_of(&usart.SR));
    EXPECT_EQ_UINT(0xFFFFFFBFu, fb_at(0)->value);
```

**Step 2: the same code on an emulated chip.** `make -C qemu test` builds `regprobe` with
`arm-none-eabi-gcc` against the real vendor headers and runs it on
`qemu-system-arm -M netduinoplus2`. Output pasted from the run (QEMU 8.2.2):

```
regprobe: register behaviour on QEMU netduinoplus2 (STM32F405 model)
-- 1. reset values, field writes --
RCC->APB1ENR after clock_on (QEMU does not model RCC) = 0x00000000
USART2->BRR = 0x0000008B  ok
USART2->CR1 (UE|TE) = 0x00002008  ok
USART2->CR2 after STOP=2 = 0x00002000  ok
USART2->CR2 after STOP=1 = 0x00000000  ok
-- 2. rc_w0 flag: SR.TC --
*
SR before (TXE|TC) = 0x000000C0  ok
SR after clear_tc (TXE) = 0x00000080  ok
SR after sending '*' = 0x000000C0  ok
SR after writing 0x00000320 (strict TC clear; the manual says 0x00000080) = 0x000003A0
-- 3. reserved bits, write side effects, read side effects (SysTick) --
LOAD after writing 0xFFFFFFFF = 0x00FFFFFF  ok
VAL after writing 0x1234 = 0x00000000  ok
CTRL, first read = 0x00010004  ok
CTRL, second read = 0x00000004  ok
-- 4. access width: NVIC priority bytes --
32-bit read of 0xE000E424 (IRQ 36..39) = 0x00400000  ok
-- 5. bit-banding --
RAM word after alias write of bit 7 = 0x00000080  ok
alias address of USART2->CR1 bit 12 = 0x420881B0  ok
CR1 after alias write 1 (M set) = 0x00003008  ok
CR1 after alias write 0 = 0x00002008  ok
alias read of CR1 bit 13 (UE) = 0x00000001  ok
-- 6. read-modify-write race, then a critical section --
ISR runs = 0x00000001  ok
CR1 (ISR's RXNEIE lost) = 0x00002048  ok
ISR runs inside the critical section = 0x00000001  ok
ISR runs after it = 0x00000002  ok
CR1 (both bits kept) = 0x00002068  ok
failed checks = 0x00000000
```

Read it section by section against the chapter:

- **1.** `APB1ENR` reads back 0 after the enable: QEMU does not model RCC, and its USART
  model needs no clock. On hardware the line should show `0x00020000` (not verified here).
- **2.** `SR` resets to `0xC0` (`TXE` and `TC`). One write of `0xFFFFFFBF` clears `TC`;
  sending a character makes hardware set it again: the bit is not ours. The fourth line is
  the wrinkle from section 4. The strict clear writes `0x320`. By the manual the result is
  `0x80`. QEMU 8.2.2 answers `0x3A0`: the flags we wrote as 1 became *set*. The model does not
  implement `rc_w0` for small written values. Nothing on real hardware is implied by that
  line; it is there to show that an emulator is somebody's reading of the manual.
- **3.** `LOAD` keeps only 24 bits: the upper byte is reserved and reads as zero. Writing
  `0x1234` to `VAL` does not store `0x1234`; any write clears the counter. `CTRL` returns
  `COUNTFLAG` (bit 16) on the first read and not on the second: the read itself cleared it.
- **4.** One *byte* store to `NVIC->IP[38]` shows up as bits 23:16 of the word at
  `0xE000E424`: byte 2 of a little-endian word, neighbours untouched.
- **5.** The alias address matches the formula:
  $\texttt{0x42000000} + 32\cdot\texttt{0x440C} + 4\cdot 12 = \texttt{0x420881B0}$.
- **6.** The race of section 5, forced. `rmw_with_interrupt_in_the_gap()` reads `CR1`, pends
  the SysTick exception by writing `SCB->ICSR`, and only then modifies and writes. The handler
  sets `RXNEIE` (`0x20`); the stale write stores `0x2048` and the bit is gone. Inside a
  critical section the same sequence leaves the request pending until `PRIMASK` is restored,
  the handler runs after the write, and `CR1` ends as `0x2068`.

```c
/* examples/qemu/main.c (excerpt) */
static void rmw_with_interrupt_in_the_gap(volatile uint32_t *reg, uint32_t bits)
{
    uint32_t value = reg_read(reg);          /* read                                      */
    SCB->ICSR = SCB_ICSR_PENDSTSET_Msk;      /* <- the interrupt request arrives here     */
    __ISB();                                 /*    and is taken before the next statement */
    value |= bits;                           /* modify (a stale copy)                     */
    reg_write(reg, value);                   /* write: the ISR's change is overwritten    */
}
```

On real hardware nobody forces the interrupt into the gap; it finds the gap by itself at the
rate computed in section 5.

**Step 3: the layer is free.** `make -C qemu show-code` prints the machine code of the
flag-clear function: `mvn.w r3, #64`, `str r3, [r0, #0]`, `bx lr`. One store, no read, no
call: the abstraction that made the code testable compiled away completely.

Commands, from `examples/`: `make test` (host tests, then QEMU), `make host-test`, `make run`,
`make asm`, `make ub-demo`, `make CC=clang`, `make SAN=1`, `make clean`.

## Common mistakes

1. **Missing `volatile`.**
   *Symptom:* a polling loop works in the debug build and hangs at `-O2`; a pulse on a pin is
   missing; adding a `printf` "fixes" it.
   *Cause:* the compiler removed or hoisted accesses it is allowed to remove for ordinary
   memory.
   *Fix:* access registers only through pointers to volatile (the CMSIS structs, or your own
   typed accessors).
   *Catch it earlier:* never hand-write a cast without `volatile`; build and test the
   optimised configuration from day one; treat "discards 'volatile' qualifier" as an error.

2. **`|=` on a write-1-to-clear register.**
   *Symptom:* an interrupt source occasionally stops firing, or events are lost when two
   happen close together.
   *Cause:* the read-modify-write wrote back every flag that was pending, clearing all of
   them.
   *Fix:* a single assignment containing only the flag to clear.
   *Catch it earlier:* look up the access type of every bit before writing the statement;
   test flag clears against a model that counts reads (`fb_reads_of(...) == 0`).

3. **Read-modify-write of a register shared with an interrupt.**
   *Symptom:* a configuration bit set by a handler disappears "randomly", once per hour.
   *Cause:* the lost update of section 5.
   *Fix:* set/clear register, critical section, or a single owner for the register.
   *Catch it earlier:* for every register a handler writes, list every other writer; force
   the interleaving in a test as `regprobe` does.

4. **Forgotten clock enable.**
   *Symptom:* every register of the peripheral reads 0 and ignores writes; no fault.
   *Cause:* the peripheral's RCC enable bit is 0.
   *Fix:* set the bit in the enable register of the right bus, read it back, then configure.
   *Catch it earlier:* make the clock enable the first statement of every init function;
   read a register back after the first write during bring-up.

5. **Setting a multi-bit field with OR only, or with `=`.**
   *Symptom:* the field ends up as the OR of the old and new values; or unrelated settings in
   the same register vanish.
   *Cause:* OR cannot clear bits; plain assignment overwrites the neighbours.
   *Fix:* clear-then-set on a copy, one write.
   *Catch it earlier:* use one helper for all field writes; in tests preset the register to
   all-ones as well as zero.

6. **Wrong offset or width in hand-written definitions.**
   *Symptom:* writes land in the neighbouring register; a 16-bit register appears to corrupt
   the next one.
   *Cause:* a missing reserved member, a typo in an offset, or a type narrower or wider than
   the register.
   *Fix:* use the vendor header, or assert offsets with `_Static_assert(offsetof(...))`.
   *Catch it earlier:* cross-check every hand-written address against the header and the
   register map table in the manual.

7. **The debugger consuming your flags.**
   *Symptom:* received bytes vanish or a flag never appears, but only while the peripheral
   register window is open.
   *Cause:* the debugger refreshes its view by reading the registers, and a read of `USART_DR`
   or of a clear-on-read status register has side effects.
   *Fix:* close the view, or watch only registers without read side effects.
   *Catch it earlier:* know which registers of the peripheral are read-sensitive before you
   open the view.

## In industry

- **CMSIS-SVD.** Vendors publish machine-readable register descriptions that include the
  access type of every field; debuggers build their peripheral views from them, and tools
  such as `svd2rust` generate type-safe accessors.
- **ST's two libraries.** The LL (low-layer) drivers are `static inline` functions over
  `SET_BIT`, `MODIFY_REG` and friends, the same pattern as `reg_io.h`. The HAL's flag macros
  (`__HAL_UART_CLEAR_FLAG`) encode the correct single-write idioms per peripheral.
- **Linux.** Kernel drivers never dereference a device address directly: they map it with
  `ioremap()` and use `readl()`/`writel()`, an access seam like the one in section 9, and
  describe fields with `GENMASK()`, `FIELD_PREP()` and `FIELD_GET()` from
  `include/linux/bitfield.h`, which derive the shift from the mask at compile time.
- **Zephyr.** `sys_read32()`/`sys_write32()` play the same role, with register base addresses
  taken from the devicetree instead of a header.
- **Coding standards.** MISRA C:2012 Rule 13.2 (evaluation order of side effects) is the rule
  behind "one volatile access per expression"; static analysers flag violations.
- **Testing practice.** Host-side fakes (Unity/CMock or a hand-written model) and emulators
  such as QEMU and Renode run in CI; hardware-in-the-loop tests remain the final word.

## Reading the documentation

| Question | Document and section |
|---|---|
| What do `rc_w1`, `rs`, `t` mean? | RM0390, documentation conventions, "List of abbreviations for registers" |
| On which bus and at which base address is a peripheral? | RM0390, "Memory and bus architecture": the register boundary addresses table. Cross-check: `xxx_BASE` in `stm32f446xx.h` |
| What is at an offset and what does each bit do? | RM0390, the peripheral's chapter, its "registers" section; then the "register map" table that closes the chapter (all registers with reset values on one page) |
| Which access sizes are allowed? | The first sentences of the same "registers" section |
| Which bit gates the clock? | RM0390, RCC chapter, the AHB1/APB1/APB2 "peripheral clock enable register" descriptions |
| Bit-band formula and regions | RM0390, "Memory and bus architecture", "Bit banding"; ARMv7-M Architecture Reference Manual for the architecture view |
| SysTick, NVIC, SCB registers | PM0214 (STM32 Cortex-M4 programming manual), "Core peripherals"; these are Arm registers and are *not* in RM0390 |
| Known deviations of the silicon | The errata sheet of the exact device (for the clock-enable delay: "Delay after an RCC peripheral clock enabling") |
| What `volatile` guarantees | C11 (N1570) 5.1.2.3 and 6.7.3; GCC manual, "When is a Volatile Object Accessed?" |

How to navigate: open the PDF bookmarks, go to the peripheral chapter, jump to its last
section (the register map) to get the overview, then read individual register descriptions
upward from there. Read the functional description only for the feature you are using. Keep
the header open in a second window and `grep` every name before you type it:

```bash
grep -n "USART_CR2_STOP" third_party/cmsis/device-stm32f4/stm32f446xx.h
```

A reference manual describes a family; the datasheet (DS10693 for the STM32F446xC/E) says
which peripherals and pins your exact part has.

## Practical lab

In [lab.md](lab.md) you are given a one-page "reference manual" for a peripheral that does
not exist, a register simulator and a failing test suite. You transcribe the register map
into a header, write mask-driven field helpers and race-free flag clears, and implement four
small operations whose bus traffic the tests count. `make test` in `lab/` fails on the
skeleton and passes when your code is correct.

## Exercises

Eleven exercises, from predicting the result of writes under each access type to designing a
guard that catches writes to reserved bits, are in [exercises.md](exercises.md). Worked
solutions are kept separately in the `solutions/` directory; attempt each exercise before
opening it.

## Knowledge check

[quiz.yaml](quiz.yaml) has 14 questions. Run `eng quiz tb-4-03-memory-mapped-io-and-registers`.
Flashcards for spaced repetition are in [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers are in [interview.yaml](interview.yaml).

1. What is memory-mapped I/O, and how does reading a peripheral register differ from reading
   a variable?
2. Why must a pointer to a hardware register be `volatile`? What does `volatile` not
   guarantee?
3. A status register's flags are write-1-to-clear. What is wrong with `REG |= FLAG;` and what
   do you write instead?
4. `PORT->ODR ^= (1 << 5);` runs in the main loop and an interrupt handler toggles another
   pin of the same port. What can go wrong and what are your options?
5. You configure a UART on a new board and nothing happens; in the debugger all of its
   registers read zero. What do you check first, and why?
6. What is bit-banding, how is the alias address computed, and when is it the wrong tool?
7. How would you structure a register-level driver so that most of it can be unit-tested on
   a PC?
8. Why do vendor headers use shift-and-mask macros instead of C bit-fields for registers?

## Summary

- A register is flip-flops behind an address decoder; the read and write strobes are signals
  the peripheral may act on, so both can have side effects and a read need not return what
  was written.
- Access registers through pointers to `volatile` objects of exactly the register's width.
  `volatile` pins the number and order of accesses; it gives no atomicity.
- The CMSIS header gives names, offsets and masks; the access type of each bit is only in the
  manual.
- Access types decide the write idiom: read-modify-write for `rw` fields, a single write
  naming only your bits for `rc_w1`, `rc_w0`, `rs` and `t`. Keep reserved bits at reset value.
- A read-modify-write is interruptible. Prefer set/clear registers, then a critical section
  that restores the previous mask; bit-banding is atomic for the CPU but still a
  read-modify-write for the register.
- Change multi-bit fields by clear-then-set on a copy with one write.
- An unclocked peripheral ignores writes: enable its RCC bit first and read it back.
- Pass the register block as a parameter and route accesses through a seam; the same source
  then runs on the target, in an emulator and in host tests that assert on bus traffic. A
  model is evidence, not proof.

## References

- STMicroelectronics, *RM0390: STM32F446xx advanced Arm-based 32-bit MCUs — Reference manual*.
  Sections cited by name: "List of abbreviations for registers", "Memory and bus
  architecture" (memory map, bit banding), RCC, GPIO, EXTI, USART and bxCAN register
  descriptions. Not available offline while writing; register names, offsets and bit
  positions were checked against the vendored header instead, and access types are stated
  from memory of the manual (unverified against the PDF).
- STMicroelectronics, *DS10693: STM32F446xC/E datasheet*.
- STMicroelectronics, *PM0214: STM32 Cortex-M4 MCUs and MPUs programming manual*, "Core
  peripherals".
- STMicroelectronics, STM32F4 device errata sheets, section "Delay after an RCC peripheral
  clock enabling" (document number for the F446 unverified).
- STMicroelectronics, CMSIS device headers `stm32f446xx.h` and `stm32f4xx.h`, vendored in
  `third_party/cmsis/device-stm32f4/`; Arm, CMSIS-Core `core_cm4.h` and `cmsis_gcc.h`,
  vendored in `third_party/cmsis/core/`.
- STMicroelectronics, STM32F4 HAL and LL drivers, <https://github.com/STMicroelectronics/stm32f4xx_hal_driver>
  (`__HAL_RCC_..._CLK_ENABLE`, `__HAL_UART_CLEAR_FLAG`; quoted from memory, unverified).
- Arm, *ARMv7-M Architecture Reference Manual* (bit-banding; SysTick, NVIC and SCB register
  descriptions), <https://developer.arm.com/documentation>.
- Arm, *AMBA APB Protocol Specification* (write and read transfers),
  <https://developer.arm.com/documentation>.
- ISO/IEC 9899:2011 (C11), 5.1.2.3 "Program execution", 6.3.2.3 "Pointers", 6.7.3 "Type
  qualifiers"; public draft N1570 at <https://www.open-std.org/jtc1/sc22/wg14/>.
- GCC manual, "When is a Volatile Object Accessed?", <https://gcc.gnu.org/onlinedocs/gcc/Volatiles.html>.
- Joseph Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed.,
  chapters on the memory system (bit-band operations) and on exceptions.
- Elecia White, *Making Embedded Systems*, 2nd ed., chapters on inputs/outputs and on
  interrupts.
- Linux kernel source, `include/linux/bitfield.h` (`FIELD_PREP`, `FIELD_GET`),
  <https://github.com/torvalds/linux>.
- QEMU 8.2.2 `netduinoplus2` machine: behaviour observed by running `examples/qemu`; limits
  listed in `firmware-labs/common/qemu-stm32f4/README.md`.
