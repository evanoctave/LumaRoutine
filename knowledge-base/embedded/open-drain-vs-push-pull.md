---
id: kb-open-drain-vs-push-pull
title: "Open-drain vs push-pull outputs"
type: note
domain: embedded
tags: [embedded, gpio, electronics]
difficulty: 2
status: draft
prerequisites: [kb-gpio-modes, kb-pull-up-pull-down-resistors]
next: [kb-i2c]
verified: false
updated: 2026-12-23
aliases: [open collector]
sources: [tb-4-04-gpio, tb-4-12-i2c]
---

# Open-drain vs push-pull outputs

A push-pull output actively drives both high and low. An open-drain output can only pull low or let go (high impedance); a resistor must supply the high level.

## Essentials

```
 push-pull                 open-drain
   VDD                       V_pull
    |                          |
  [high switch]               [R]
    +--- pin                   +--- pin ---(other open-drain devices)
  [low switch]               [low switch]
    |                          |
   GND                        GND
```

| Property | Push-pull | Open-drain |
|---|---|---|
| Edges | fast both ways | fast fall, rise limited by $RC$ |
| Several drivers on one wire | no (contention) | yes: wired-AND, any device can pull low |
| Level translation | no | yes, pull up to the other supply if the pin tolerates it |
| Typical uses | SPI, UART TX, LEDs | I2C, shared interrupt lines, reset lines, 1-Wire |

(SPI is Serial Peripheral Interface, UART TX a serial transmit line, I2C Inter-Integrated Circuit.)

Smallest safe pull-up, from the driver's guaranteed low-level current:

$$R_{min} = \frac{V_{DD} - V_{OL,max}}{I_{OL}}$$

For 3.3 V I2C with $V_{OL}$ = 0.4 V and 3 mA this is about 967 Ω.

On STM32, set `OTYPER` to open-drain. The input register still reads the real pin level, so you can write 1 and observe whether someone else holds the line low.

## Pitfalls

- Open-drain with no pull-up: the line never goes reliably high.
- Two push-pull outputs on one net driving opposite levels: a near short circuit.
- Using open-drain at high bit rates and finding rounded edges that miss the threshold.
- Pulling up to 5 V on a pin that is not 5 V tolerant.
- Writing code that assumes writing 1 means the pin is high. In open-drain it means "released".

## Related

- [[gpio-modes]]
- [[pull-up-pull-down-resistors]]
- [[i2c]]
- [[one-wire]]
- [[level-shifting]]
