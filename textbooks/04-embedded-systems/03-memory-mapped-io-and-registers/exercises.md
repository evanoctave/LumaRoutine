---
id: tb-4-03-memory-mapped-io-and-registers-exercises
title: "Exercises — Memory-mapped I/O and registers"
type: doc
domain: embedded
tags: [exercises, mmio, registers, volatile, read-modify-write]
updated: 2026-12-22
---

# 4.03 — Memory-mapped I/O and registers: exercises

Eleven exercises for [chapter 4.03](README.md). Difficulty: ★ recall and direct application,
★★ needs a careful trace or calculation, ★★★ needs design decisions or a careful
implementation, ★★★★ open-ended.

Write your answer down before you check it. For implementation exercises, write the tests too,
compile with `-std=c11 -Wall -Wextra -Wpedantic -Werror` and run under
`-fsanitize=address,undefined`. The single-header test framework is
`reusable-libraries/c/test-framework/utest.h`; plain `assert` is also enough. You may look up
names in `third_party/cmsis/device-stm32f4/stm32f446xx.h`.

## 1. Read is not the inverse of write ★

A program writes a value to a peripheral register and immediately reads the same address. Give
three different hardware reasons why the value read may differ from the value written, with one
concrete STM32 or Cortex-M register for each. Then explain, in terms of bus signals, why
*reading* a register can change the state of a peripheral.

## 2. Access-type algebra ★★

The invented register `FLAGR` has these bits; reserved bits read as 0.

| Bits | Access type |
|---|---|
| 1:0 | `rw` |
| 3:2 | `rc_w1` |
| 5:4 | `rc_w0` |
| 6 | `rs` |
| 7 | `t` (toggle) |
| 31:8 | reserved |

It currently reads `0xB6`. No hardware event occurs while the code runs.

```c
FLAGR = 0x5Au;
/* (a) what does FLAGR read now? */
FLAGR |= 0x04u;
/* (b) and now? */
```

Show the result of each access type separately. Then explain what the author of the second
statement probably intended and what it actually did to bits other than bit 2.

## 3. Addresses, aliases and fields ★★

Using the header and the formulas of the chapter, and showing your working:

1. What is the address of `GPIOB->BSRR`?
2. What is the bit-band alias address of bit 7 of `GPIOB->ODR`?
3. A copy of `SPI_CR1` reads `0x037F`. What value must be written so that the `BR` field holds
   3 and everything else is unchanged? What would `SPI2->CR1 |= 3u << SPI_CR1_BR_Pos;` have
   produced?
4. A colleague writes the field update as two statements, first `&= ~SPI_CR1_BR;` and then
   `|= ...`. What value does the peripheral hold between them, and why can that matter?

## 4. Four defects ★★

Find every defect in this code. For each, say what the compiler or the hardware is allowed to
do, and write the corrected line. `USART_SR.RXNE` is bit 5.

```c
#include <stdint.h>

static uint32_t *volatile sr = (uint32_t *)0x40004400u;                   /* (A) */
static volatile uint32_t *const dr = (volatile uint32_t *)0x40004404u;

uint32_t uart_status_and_data(void)
{
    while ((*sr & (1u << 5)) == 0u) {
    }
    uint32_t both = (*sr << 16) | *dr;                                    /* (B) */
    uint8_t low = *(uint8_t *)dr;                                         /* (C) */
    return both ^ low;
}

void short_delay(void)
{
    for (uint32_t i = 0u; i < 1000u; i++) {                               /* (D) */
    }
}
```

## 5. Slot registers ★★★

Several registers are arrays of equal-width fields: `GPIOx_MODER` holds sixteen 2-bit slots,
`GPIOx_AFR[0]` eight 4-bit slots. Implement

```c
bool     reg_slot_write(volatile uint32_t *reg, unsigned slot, unsigned width, uint32_t value);
uint32_t reg_slot_read(const volatile uint32_t *reg, unsigned slot, unsigned width);
```

Requirements:

- `width` is valid when it is between 1 and 32 and divides 32; `slot` must lie inside the
  register for that width.
- An invalid slot or width, or a value that does not fit, makes `reg_slot_write` return
  `false` without accessing the register. `reg_slot_read` returns 0 for an invalid request.
- A successful write performs exactly one read and one write and changes only its slot.
- No execution path may invoke undefined behaviour, including for `width == 32`.

Write tests that would catch an implementation that only ORs the value in.

## 6. How often does it fail? ★★

A main loop performs 2000 read-modify-writes per second on a timer register. An interrupt
handler performs 500 per second on the same register. The vulnerable window is 5 CPU cycles.
The two activities are not synchronised with each other.

1. Estimate the rate of lost updates and the mean time between them at 16 MHz and at 180 MHz.
2. A test run lasts 10 seconds. Using a Poisson model, estimate the probability that it
   observes no failure at each clock speed.
3. Name two situations in which the model's assumption is badly wrong, one that makes the real
   rate much higher and one that makes it zero.

## 7. A critical section you can test ★★★

Write `reg_modify_locked()`, a read-modify-write protected by an interrupt lock that is
*passed in* as two function pointers: "save the current state and disable" and "restore this
state". Then write a host model in which an interrupt request can be raised at a chosen moment
and is taken only while interrupts are enabled. Your tests must demonstrate:

- without the lock, a handler's update to the same register is lost;
- with the lock, both updates survive and the order of events is what you expect;
- a caller that already had interrupts disabled still has them disabled afterwards.

State which CMSIS functions would implement the two pointers on a Cortex-M4.

## 8. Review these four statements ★★★

Each function below was submitted for review. For each one say whether it is correct, harmless
but wrong in style, or a bug; describe the exact sequence of bus transactions; describe a
scenario in which it misbehaves if it can; and give the replacement. `BITBAND_WORD(reg, bit)`
is an lvalue for the bit-band alias word of that bit.

```c
void exti13_ack(void)                  { EXTI->PR |= EXTI_PR_PR13; }
void can_release_fifo0(CAN_TypeDef *c) { c->RF0R |= CAN_RF0R_RFOM0; }
void led_on(void)                      { GPIOA->BSRR |= GPIO_BSRR_BS5; }
void uart2_ack_tc(void)                { BITBAND_WORD(USART2->SR, 6u) = 0u; }
```

## 9. Works in the emulator, silent on the board ★★

This initialisation passes under QEMU `netduinoplus2`. On a NUCLEO-F446RE the USART stays
dead.

```c
void uart2_init(void)
{
    USART2->BRR = 0x8Bu;
    RCC->AHB1ENR |= RCC_APB1ENR_USART2EN;
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE;
}
```

Identify every problem, explain why the compiler cannot help, predict what a debugger would
show for the USART2 registers, and explain why the emulator did not notice. Rewrite the
function.

## 10. A fake that polices the manual ★★★★

An invented timer `TMR` has four consecutive 32-bit registers.

| Offset | Register | Contents |
|---|---|---|
| 0x00 | `CR` | bit 0 `EN`, bit 1 `ONESHOT`, bits 7:4 `DIV`, all `rw`; other bits reserved |
| 0x04 | `SR` | bit 0 `OVF`, bit 1 `CMPF`, both `rc_w1`; other bits reserved |
| 0x08 | `CMD` | write-only: bit 0 `RESTART`, bit 1 `LATCH`; reads as 0 |
| 0x0C | `CNT` | read-only counter |

Reserved bits must be written as 0. This driver function has been in the code base for a month
(`rd` and `wr` are the access seam):

```c
void tmr_start(tmr_regs_t *t, uint32_t div)
{
    wr(&t->CR, 0xFFFFFF00u | (div << 4) | 1u);
    wr(&t->CMD, rd(&t->CMD) | 1u);
    wr(&t->SR, rd(&t->SR) | 1u);
}
```

Design and implement a host-side guard behind `rd`/`wr` that *counts rule violations* by
itself, so that a test fails without the test author having to know where the bug is. It must
detect at least: a 1 written to a reserved bit, a read of a write-only register, a write to a
read-only register, and a read-modify-write of a register containing `rc_w1` flags. Show that
it finds the defects above, fix the function, and show that the fixed version produces no
violation. Finally, describe one legal access pattern that your read-modify-write detector
would wrongly report, or one illegal pattern it would miss.

## 11. Design the seam for a timeout ★★★

`usart_min_putc()` (see `examples/usart_min.h`) polls `SR.TXE` at most `max_polls` times and
writes `DR` only if the flag was seen. You want host tests for three cases: the flag is already
set; it becomes set on the fifth poll; it never becomes set.

1. A plain struct in RAM cannot express one of these cases. Which, and why?
2. Specify (interface and behaviour, about one page) the smallest extension to a fake bus that
   can express all three, and list the assertions each test makes.
3. `max_polls` is used as a timeout. What is wrong with that as a specification of time, and
   what would you pass in instead?
4. List three properties of the real system that these passing tests say nothing about.
