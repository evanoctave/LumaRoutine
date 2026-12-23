---
id: kb-i2c-addressing-and-pullups
title: "I2C addressing and pull-up resistors"
type: note
domain: embedded
tags: [i2c, pullups, addressing]
difficulty: 3
status: draft
prerequisites: [i2c, rc-circuits-and-time-constants]
next: []
verified: false
updated: 2026-12-23
aliases: [I2C pull-ups, I2C address]
sources: [tb-4-12-i2c]
---

# I2C addressing and pull-up resistors

An I2C (Inter-Integrated Circuit) target is selected by the 7-bit address in the first byte after a start condition. The bus's high level comes only from pull-up resistors, whose value is bounded below by sink current and above by rise time.

## Addressing

The first byte on the wire is `(addr << 1) | rw`. A datasheet that lists `0xD0` / `0xD1` is giving the shifted form of 7-bit address `0x68`. Addresses `0000xxx` and `1111xxx` are reserved (general call, 10-bit addressing and others), leaving `0x08` to `0x77`. Two identical chips need different address-pin straps or a bus multiplexer.

```c
#include <stdint.h>

/* rw: 0 = write, 1 = read */
uint8_t i2c_address_byte(uint8_t addr7, unsigned rw)
{
    return (uint8_t)(((addr7 & 0x7Fu) << 1) | (rw & 1u));
}
```

## Pull-up limits (UM10204)

$$R_{min} = \frac{V_{DD} - V_{OL}}{I_{OL}} \qquad R_{max} = \frac{t_r}{0.8473\, C_b}$$

$C_b$ is total bus capacitance; $t_r$ is measured between 30 % and 70 % of $V_{DD}$, hence $\ln(0.7/0.3) = 0.8473$.

| Mode | $t_r$ max | $C_b$ max | $R_{max}$ at 100 pF |
|---|---|---|---|
| Standard | 1000 ns | 400 pF | 11.8 kΩ |
| Fast | 300 ns | 400 pF | 3.5 kΩ |
| Fast-mode Plus | 120 ns | 550 pF | 1.4 kΩ |

At $V_{DD}$ = 3.3 V with $V_{OL}$ = 0.4 V and $I_{OL}$ = 3 mA, $R_{min}$ = 967 Ω. Values such as 2.2 kΩ to 4.7 kΩ suit many short buses; confirm with a scope that the edge meets $t_r$.

## Pitfalls

- Several breakout boards each with their own pull-ups: the parallel combination can fall below $R_{min}$.
- Long cables: capacitance rises and edges become slow ramps.
- Pulling up to 5 V with a 3.3 V device that is not 5 V tolerant; see [[level-shifting]].
- Scanning with a tool and reporting `addr << 1` and `addr` as two devices.

## Related

- [[i2c]]
- [[pull-up-pull-down-resistors]]
- [[rc-circuits-and-time-constants]]
- [[oscilloscope-basics]]
- [[procedure-debug-i2c-bus]]
