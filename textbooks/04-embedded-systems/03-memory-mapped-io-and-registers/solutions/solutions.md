---
id: tb-4-03-memory-mapped-io-and-registers-solutions
title: "Solutions — Memory-mapped I/O and registers"
type: doc
domain: embedded
tags: [solutions, mmio, registers, volatile, read-modify-write]
updated: 2026-12-22
---

# Solutions — 4.03 Memory-mapped I/O and registers

Read a solution only after you have written your own. The source files for exercises 2, 5, 7
and 10 are in this directory; `make test` builds and runs them (gcc 13.3 and clang 18.1 on
Linux x86-64, also with `SAN=1`; not built on macOS). The lab's reference solution is in
`lab/`.

## 1. Read is not the inverse of write

Writes and reads go through separate logic, so there is no reason for them to agree.

1. **Two different registers share an address.** `USART_DR` writes go to the transmit data
   register; reads come from the receive data register.
2. **The write is a command, not data.** `GPIOx_BSRR` stores nothing (the effect is in `ODR`)
   and reads as 0. Any write to SysTick `VAL` clears the counter.
3. **Not every bit is a software-writable flip-flop.** Reserved and read-only bits ignore
   writes (SysTick `LOAD` keeps 24 bits), `rc_w1` and `rc_w0` bits react to a written value by
   clearing or doing nothing, and status bits are changed by hardware at any time.

Other valid reasons: the peripheral clock is off, so nothing is captured; the access had the
wrong width.

A read produces a bus transaction in which the address decoder asserts a read select for that
register. The peripheral can connect that signal to more than the read multiplexer: to the
reset input of a flag flip-flop, or to the read pointer of a FIFO. That is how reading
`USART_DR` clears `RXNE` and reading SysTick `CTRL` clears `COUNTFLAG`.

## 2. Access-type algebra

Start: `0xB6 = 1011 0110`, so bits 1:0 = `10`, bit 2 = 1, bit 3 = 0, bits 5:4 = `11`,
bit 6 = 0, bit 7 = 1.

**(a)** Write `0x5A = 0101 1010`.

| Bits | Old | Written | Rule | New |
|---|---|---|---|---|
| 1:0 `rw` | `10` | `10` | take written | `10` |
| 2 `rc_w1` | 1 | 0 | no effect | 1 |
| 3 `rc_w1` | 0 | 1 | clear (already 0) | 0 |
| 4 `rc_w0` | 1 | 1 | no effect | 1 |
| 5 `rc_w0` | 1 | 0 | clear | 0 |
| 6 `rs` | 0 | 1 | set | 1 |
| 7 `t` | 1 | 0 | no effect | 1 |

Result `1101 0110 = 0xD6`.

**(b)** `|=` reads `0xD6` and writes `0xD6 | 0x04 = 0xD6`. Bits 1:0 are rewritten unchanged.
Bit 2 receives a 1 and **clears**. Bit 4 receives a 1, no effect. Bit 6 receives a 1 and stays
set. Bit 7 receives a 1 and **toggles** to 0. Result `0101 0010 = 0x52`.

The author probably meant "set bit 2". Software cannot set an `rc_w1` bit at all. The
statement cleared the flag it meant to set and, as a side effect, toggled bit 7: a
read-modify-write writes back every bit that read as 1, and for `rc_w1` and `t` bits writing
back a 1 is an action. `ex02_access_algebra.c` executes these rules and checks both values.

## 3. Addresses, aliases and fields

1. `GPIOB_BASE = AHB1PERIPH_BASE + 0x400 = 0x40020400`; `BSRR` is at offset `0x18`:
   **`0x40020418`**.
2. `ODR` is at `0x40020414`, byte offset `0x20414` from `0x40000000`.
   $\texttt{0x42000000} + 32\cdot\texttt{0x20414} + 4\cdot 7 = \texttt{0x42000000} +
   \texttt{0x408280} + \texttt{0x1C} =$ **`0x4240829C`**.
3. `BR` is bits 5:3, mask `0x38`. $\texttt{0x037F} \wedge \lnot\texttt{0x38} =
   \texttt{0x0347}$; OR with $3 \ll 3 = \texttt{0x18}$ gives **`0x035F`**. With OR only:
   `0x037F | 0x18 = 0x037F`, so the field stays 7 and nothing changes.
4. Between the statements the register holds `0x0347`, that is `BR = 0`, the fastest
   prescaler. In this value `SPE` (bit 6) is set, so the peripheral is enabled; if a transfer
   is in progress or starts in that window it can be clocked far faster than the slave
   allows. (The manual also says not to change `BR` while a transfer is ongoing.) There is a
   second cost: two read-modify-writes are two race windows. Modify a copy and write once.

## 4. Four defects

**(A)** `volatile` qualifies the pointer variable, not the register. Accesses through `*sr`
are ordinary accesses, which the compiler may merge or cache. It may appear to work, because
reloading a volatile pointer often forces a reload of what it points to, but nothing
guarantees that.

```c
static volatile uint32_t *const sr = (volatile uint32_t *)0x40004400u;
```

**(B)** The two operands of `|` are unsequenced, so the compiler chooses whether `SR` or `DR`
is read first. Reading `DR` clears `RXNE` and takes part in the clearing sequence for the
error flags, so reading `DR` first can give a status that no longer describes the byte.

```c
uint32_t status = *sr;
uint32_t data = *dr;
uint32_t both = (status << 16) | data;
```

**(C)** Three problems in one expression: the cast discards `volatile`; it changes the access
width to a byte on a register documented for word or half-word access; and it reads `DR` a
*second* time, which consumes whatever is now in the receive register. Extract the byte from
the value already read:

```c
uint8_t low = (uint8_t)data;
```

**(D)** The loop has no observable effect, so it may be deleted entirely. Use a hardware timer
(SysTick, or a TIM) and poll its volatile flag. A `volatile` loop counter keeps the loop but
its duration still depends on clock, flash wait states and compiler version.

Also worth fixing: the magic numbers, and the unbounded wait.

## 5. Slot registers

The full source with four tests is `ex05_reg_slots.c`. The two points that decide correctness:

- **The width-32 case.** `(1u << width) - 1u` is undefined for `width == 32`, so the mask
  helper special-cases it. Once the request is validated, `slot * width` is at most 31.
- **Order of checks and accesses.** Validate first, then read, clear, OR, write once.

A test that catches the OR-only implementation presets the slot to ones and writes zeros, as
`moder_style_two_bit_slots` does for slot 15 of `0xA8000000`. A test that only writes into
zeroed registers passes for the broken code.

## 6. How often does it fail?

$\lambda \approx f_m f_i t_w$.

| Clock | $t_w$ | $\lambda$ | Mean time between failures | $P(\text{none in }10\,\text{s}) = e^{-10\lambda}$ |
|---|---|---|---|---|
| 16 MHz | 312.5 ns | 0.3125 /s | 3.2 s | $e^{-3.125} \approx 0.044$ |
| 180 MHz | 27.8 ns | 0.0278 /s | 36 s | $e^{-0.278} \approx 0.76$ |

At the higher clock a 10-second test passes three times in four while the product fails about
a hundred times an hour. A faster clock hides the bug; it does not fix it.

The model assumes the two activities have no phase relationship. **Much higher:** the main
loop is woken by the same timer that raises the interrupt, or the interrupt is caused by the
main loop's own register access, so the handler preferentially lands at the same point each
time. **Zero:** the handler cannot preempt the other context at that point (the writes happen
in one context, or with interrupts masked, or the schedule guarantees they never overlap in
time). "Zero by schedule" is fragile: it ends when someone changes a timing.

## 7. A critical section you can test

Full source: `ex07_locked_modify.c`. The core is

```c
uint32_t saved = lock->save_and_disable();
uint32_t value = bus->read(reg);
bus->write(reg, (value & ~clear_mask) | set_mask);
lock->restore(saved);
```

The model keeps a "pending" and an "enabled" flag and takes the interrupt whenever both are
true. The fake `read` raises the request immediately after sampling the register, the worst
possible moment. Each event appends a letter to a log, so the tests assert `RIW` without the
lock (handler between read and write, update lost) and `LRWUI` with it. The third test starts
with interrupts disabled and checks that `I` never appears and the request stays pending.

On the target, `save_and_disable` is `__get_PRIMASK()` followed by `__disable_irq()`, and
`restore` is `__set_PRIMASK(saved)`. A lock that ends with `__enable_irq()` passes the first
two tests and fails the third; that test exists for exactly that mistake.

## 8. Review these four statements

**`EXTI->PR |= EXTI_PR_PR13;` — bug.** Read `PR`, OR, write `PR`. Every line that was pending
is written back as 1 and cleared. Lines 10 to 15 share one interrupt handler, so an event on
line 12 that arrives together with line 13 disappears. Replacement, one write:
`EXTI->PR = EXTI_PR_PR13;`

**`c->RF0R |= CAN_RF0R_RFOM0;` — bug.** Read, OR, write. `FMP0` is read-only, so writing it
back is harmless. `FULL0` and `FOVR0` are `rc_w1`: if either read as 1 it is cleared, and an
overrun goes uncounted. Replacement: `c->RF0R = CAN_RF0R_RFOM0;`

**`GPIOA->BSRR |= GPIO_BSRR_BS5;` — works, but wrong.** `BSRR` is write-only and reads as 0,
so the value written is just `BS5`. It costs a useless bus read, and it tells the reader that
the register holds state that must be preserved. Replacement: `GPIOA->BSRR = GPIO_BSRR_BS5;`

**Bit-band write of 0 to `SR.TC` — bug (rare).** The store to the alias becomes a
read-modify-write of the whole of `SR` in the bus interface: read `SR`, clear bit 6, write the
word. It cannot be split by an interrupt, but hardware is not an interrupt. A flag such as
`RXNE` that is 0 at the read and set before the write is written as 0 and cleared, and the
byte is never signalled. Flags already set are written back as 1, which for `rc_w0` has no
effect. Replacement: a single word write with 0 only in `TC`; the strict form that leaves
reserved bits 0 is

```c
USART2->SR = (USART_SR_CTS | USART_SR_LBD | USART_SR_TC | USART_SR_RXNE) & ~USART_SR_TC;
```

(On a 64-bit host the `unsigned long` expression needs a cast to `uint32_t`.)

## 9. Works in the emulator, silent on the board

1. `BRR` is written while the peripheral has no clock, so the write is lost.
2. The enable bit is written to the wrong register: `AHB1ENR` instead of `APB1ENR`. Bit 17 of
   `AHB1ENR` is not the USART2 enable. The USART2 clock is never switched on, so the `CR1`
   write is lost too.
3. Even with the right register there is no read-back before the first peripheral access.

The compiler cannot help because the masks are plain integers and every enable register is a
`uint32_t`; nothing in the type system connects `APB1ENR` to `RCC_APB1ENR_...`. A naming
convention (the macro names the register) is the only link, so read it when reviewing.

In the debugger, `BRR`, `CR1` and `SR` all read 0. `SR` is the clue: its reset value is
`0xC0`, so a zero there means the block is not responding at all. QEMU does not model RCC and
its USART works without a clock, so all three writes take effect.

```c
void uart2_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;                 /* dummy read */
    USART2->BRR = 0x8Bu;                /* depends on the APB1 clock; 16 MHz, 115200 baud */
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE;
}
```

A real board also needs PA2 put into its alternate function, which the original omits as
well; that is chapter [4.04 GPIO](../../04-gpio/README.md). Nothing here was run on hardware.

## 10. A fake that polices the manual

Full source: `ex10_reserved_guard.c`. The idea is to turn the manual's sentences into a table,
one row per register (`defined` bits, `rc_w1` bits, write-only, read-only), and check every
access against it:

- reserved write: `(value & ~defined) != 0`;
- write-only read, read-only write: the flags in the table;
- read-modify-write of flags: a write to a register with `rc_w1` bits when the *immediately
  preceding* access was a read of that same register.

The given function produces one reserved-bit write, one write-only read and one
read-modify-write of `SR`, and the test also shows the damage: `CMPF` is gone. The fixed
version writes `SR` and `CMD` once with only the intended bit, and read-modify-writes only
`CR`, after validating `div`.

Limits of the detector. **False positive:** reading `SR` to decide something and then writing
the constant `TMR_SR_OVF` is correct code, yet looks like read-modify-write. **False
negative:** read `SR`, read `CNT`, then write `SR` with the old value plus a bit: the
intervening access hides it. A tracing heuristic cannot know where a written value came from.
A stronger rule checks the value instead: flag any write that carries a 1 for a flag the
driver did not ask to clear, which needs the test to state the intent. Note also that for
`rc_w1`, a flag clear based on a previous read (`wr(SR, pending)`) is legitimate, as in the
lab's `evc_take_events`.

## 11. Design the seam for a timeout

1. "Set on the fifth poll". RAM changes only when the program writes it, and the code under
   test is inside its loop, so the test has no point at which to change `SR`.
2. One scripted event is enough:

   ```c
   /* After the n-th bus read of *reg has returned its value (n >= 1), OR `bits` into *reg.
    * One event per register; fb_reset() removes it. */
   void fb_set_after_reads(volatile uint32_t *reg, size_t n, uint32_t bits);
   ```

   For "seen on the fifth poll", arm it with `n = 4`. Assertions:

   | Case | Return | Reads of `SR` | Writes of `DR` |
   |---|---|---|---|
   | already set | `true` | 1 | 1, with the character |
   | set for poll 5 | `true` | 5 | 1, and it is the last access recorded |
   | never, `max_polls = 10` | `false` | 10 | 0 |

   Add `max_polls = 0` (no access at all, returns `false`) to pin down the boundary.
3. A poll count is not a duration: the time per iteration depends on the core and bus clocks,
   flash wait states and optimisation level. Pass a deadline and a clock, for example a
   `uint32_t (*now_us)(void)` function pointer and a timeout in microseconds, and compare with
   unsigned subtraction so that counter wrap-around is handled. The fake clock then also makes
   the timeout testable without waiting.
4. Any three of: that `TXE` really behaves as the model says; that the peripheral is clocked
   and the pins are configured; that the baud rate is right; real elapsed time; access width
   and bus behaviour on silicon; behaviour when an interrupt also writes `DR`; errata.

## Lab notes

The reference solution is `lab/`. Three decisions are worth comparing with yours.

- The position of a field is never used as a shift count. `mask & (~mask + 1u)` is the lowest
  set bit, equal to $2^{pos}$; multiplying by it shifts left and dividing by it shifts right.
  A loop or a de Bruijn table that finds the position is equally acceptable if a zero mask and
  bit 31 are handled.
- `evc_take_events` writes back the value it *sampled*, masked to the event flags. Writing
  `EVC_STAT_EVENTS_Msk` would acknowledge events that arrived after the read and were never
  reported.
- `CAPT` is `const volatile`, so the negative compile test fails to compile for the reason
  the manual gives, and the gap at offset `0x0C` is an explicit reserved member guarded by
  `_Static_assert`.
