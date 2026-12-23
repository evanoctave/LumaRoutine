---
id: kb-register-access-patterns
title: "Register access patterns"
type: note
domain: embedded
tags: [embedded, registers, bit-manipulation]
difficulty: 2
status: draft
prerequisites: [kb-memory-mapped-io, kb-bitwise-operations]
next: [kb-critical-sections]
verified: false
updated: 2026-12-23
aliases: [read-modify-write]
sources: [tb-4-03-memory-mapped-io-and-registers]
---

# Register access patterns

A register access pattern is the exact sequence of reads and writes that changes one field or flag without disturbing anything else. Which pattern is correct depends on the bit's access type in the reference manual, not on C.

## Essentials

```c
#include <stdint.h>

/* Read-modify-write of one multi-bit field. */
void field_write(volatile uint32_t *reg, uint32_t mask, unsigned pos, uint32_t value)
{
    uint32_t v = *reg;                /* one read  */
    v &= ~mask;
    v |= (value << pos) & mask;
    *reg = v;                         /* one write: no illegal intermediate state */
}

/* Write-1-to-clear flag: write only the bit to clear. */
void clear_w1c(volatile uint32_t *reg, uint32_t flag)
{
    *reg = flag;
}

/* Write-0-to-clear flag: ones leave the other flags alone. */
void clear_w0c(volatile uint32_t *reg, uint32_t flag)
{
    *reg = ~flag;
}
```

| Access type | STM32F446 example | How to use it |
|---|---|---|
| read/write | `GPIOx->MODER` | read-modify-write |
| write-only set/reset | `GPIOx->BSRR` | single write; bits 0-15 set, bits 16-31 reset |
| write 1 to clear | `EXTI->PR`, `DMA->LIFCR` | plain assignment, never `\|=` |
| write 0 to clear | `TIMx->SR` | write the inverted mask |
| cleared by a read | `USART_SR.RXNE` via reading `DR` | read exactly once and keep the value |

(EXTI is the external interrupt controller, DMA direct memory access, TIM a timer, USART the serial port.)

## Pitfalls

- `EXTI->PR |= bit;` reads every pending flag and writes them all back as ones, clearing events you never handled.
- A read-modify-write is several instructions. An interrupt that changes the same register in between has its change overwritten. Use a set/reset register or a [[critical-sections|critical section]].
- Clearing a field and setting it with two separate writes can pass through a mode that glitches a pin.
- Assigning with `=` to a configuration register when you meant to change one field wipes reset values that were not zero (`GPIOA->MODER` keeps the debug pins in alternate function mode).
- Writing to reserved bits. Preserve their reset value unless the manual says otherwise.
- Inspecting a read-sensitive register in a debugger can clear the flag you are looking for.

## Related

- [[memory-mapped-io]]
- [[bitwise-operations]]
- [[snippet-bit-set-clear-toggle]]
- [[snippet-bit-field-extract-insert]]
- [[critical-sections]]
