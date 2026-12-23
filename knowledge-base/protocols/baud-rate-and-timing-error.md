---
id: kb-baud-rate-and-timing-error
title: "Baud rate and timing error"
type: note
domain: embedded
tags: [uart, baud, timing]
difficulty: 2
status: draft
prerequisites: [uart, clock-trees-and-plls]
next: []
verified: false
updated: 2026-12-23
aliases: [baud error, BRR]
sources: [tb-4-10-uart]
---

# Baud rate and timing error

Baud rate is the number of line symbols per second; for a [[uart|UART]] one symbol is one bit. Each end divides its own clock to make that rate, so the achieved rate is rarely exact. The receiver realigns only at each start bit, and the mismatch accumulates across the frame.

## Error budget

For 8N1 the stop bit is sampled 9.5 bit times after the start edge. The sample must stay within half a bit of its target:

$$9.5\,|\varepsilon| < 0.5 \;\Rightarrow\; |\varepsilon| < 5.3\,\%$$

This is the ideal limit for the *sum* of both ends' errors. Sampling granularity, edge distortion and noise use part of it, so aim for about 2 % or better per end. The reference manual of each part states the receiver's real tolerance.

## STM32F4, 16x oversampling

$$\text{BRR} = \text{round}\!\left(\frac{f_{PCLK}}{\text{baud}}\right),\qquad \text{actual} = \frac{f_{PCLK}}{\text{BRR}}$$

`BRR` holds USARTDIV as 12 integer and 4 fraction bits, which is why the rounded ratio can be written directly. This holds with `OVER8` = 0 in `USART_CR1`.

| $f_{PCLK}$ | Target | BRR | Actual | Error |
|---|---|---|---|---|
| 16 MHz | 115200 | 139 | 115108 | -0.08 % |
| 45 MHz | 115200 | 391 | 115090 | -0.10 % |

## AVR at 16 MHz (ATmega328P, Arduino Uno)

$\text{baud} = f/(16(\text{UBRR}+1))$, or divide by 8 in double-speed mode. At 115200: UBRR 8 gives 111111 (-3.5 %); double speed with UBRR 16 gives 117647 (+2.1 %).

```c
#include <stdint.h>

/* Signed error in parts per million of the rate produced by an integer divider. */
int32_t baud_error_ppm(uint32_t clk_hz, uint32_t divider, uint32_t baud)
{
    int64_t actual_x1e6 = (int64_t)clk_hz * 1000000 / divider;
    return (int32_t)(actual_x1e6 / baud - 1000000);
}
```

## Pitfalls

- Computing BRR from the core clock when the USART sits on a slower peripheral bus (APB).
- Changing the clock setup and keeping the old divider.
- Using an imprecise internal RC oscillator over a wide temperature range without checking its tolerance in the datasheet.
- Garbage that looks consistent usually means a wrong rate: measure one bit width with a [[logic-analyzer-basics|logic analyzer]]; the rate is its reciprocal.

## Related

- [[uart]]
- [[clock-trees-and-plls]]
- [[crystal-oscillators]]
- [[can-bit-timing]]
- [[procedure-debug-uart-no-output]]
