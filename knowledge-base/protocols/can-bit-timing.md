---
id: kb-can-bit-timing
title: "CAN bit timing"
type: note
domain: embedded
tags: [can, timing]
difficulty: 4
status: draft
prerequisites: [can-bus, clock-trees-and-plls]
next: []
verified: false
updated: 2026-12-23
aliases: [time quanta, CAN sample point]
sources: [tb-4-13-can-bus]
---

# CAN bit timing

CAN (Controller Area Network) has no clock wire, so each controller builds a bit from an integer number of time quanta (TQ) and resynchronises on edges. The settings choose the bit rate and the point in the bit where the bus is sampled.

## Structure (STM32 bxCAN naming)

```
| SYNC (1 TQ) |      BS1 (1..16 TQ)      | BS2 (1..8 TQ) |
                                         ^ sample point
```

$$t_q = \frac{\text{prescaler}}{f_{PCLK1}},\quad N = 1 + BS1 + BS2,\quad \text{bit rate} = \frac{f_{PCLK1}}{\text{prescaler}\cdot N},\quad \text{sample} = \frac{1+BS1}{N}$$

SJW (synchronisation jump width, 1 to 4 TQ) limits how far one resynchronisation can lengthen or shorten a bit. The `CAN_BTR` fields `BRP`, `TS1`, `TS2` and `SJW` hold **value minus 1**.

## Worked example

$f_{PCLK1}$ = 45 MHz, 500 kbit/s: prescaler × N = 90. Prescaler 6 and N = 15, with BS1 = 12 and BS2 = 2, gives a sample point of 13/15 = 86.7 %. A target near 87.5 % is a common convention (CANopen recommends it); what matters is that all nodes are close to each other.

```c
#include <stdint.h>

/* Returns the prescaler for an exact bit rate with n time quanta, or 0. */
uint32_t can_prescaler(uint32_t pclk_hz, uint32_t bitrate, uint32_t n)
{
    uint32_t tq_rate = bitrate * n;
    if (tq_rate == 0u || pclk_hz % tq_rate != 0u) {
        return 0u;
    }
    uint32_t p = pclk_hz / tq_rate;
    return p <= 1024u ? p : 0u;
}
```

## Constraints

Longer buses need lower rates, because arbitration and acknowledgement require a signal to go to the far node and back within one bit, including transceiver delay. 1 Mbit/s is limited to a few tens of metres.

## Pitfalls

- Using the core clock instead of the APB1 peripheral clock.
- Writing the human value into `CAN_BTR` without subtracting 1.
- Accepting a bit rate that is "close". Choose a clock that divides exactly.
- Running CAN from an inaccurate RC oscillator; use a crystal.
- Matching bit rate but very different sample points: errors appear only on long or loaded buses.

## Related

- [[can-bus]]
- [[can-error-handling]]
- [[clock-trees-and-plls]]
- [[baud-rate-and-timing-error]]
- [[crystal-oscillators]]
