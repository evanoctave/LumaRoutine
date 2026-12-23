---
id: kb-pull-up-pull-down-resistors
title: "Pull-up and pull-down resistors"
type: note
domain: embedded
tags: [embedded, gpio, electronics]
difficulty: 1
status: draft
prerequisites: [kb-gpio-modes]
next: [kb-debouncing, kb-i2c-addressing-and-pullups]
verified: false
updated: 2026-12-23
aliases: [pull resistors]
sources: [tb-4-04-gpio, tb-5-08-analog-digital-interfacing]
---

# Pull-up and pull-down resistors

A pull-up or pull-down resistor gives a signal a defined level when nothing is actively driving it: a weak connection to the supply (pull-up) or to ground (pull-down) that any real driver can override.

## Essentials

```
 VDD                     pin ---+--- button --- GND
  |                             |
 [R]   pull-up             (switch open: pin reads 1)
  |                        (switch closed: pin reads 0, "active low")
  +--- pin
```

Current while the line is held at the opposite level:

$$I = V_{DD}/R$$

With 3.3 V and 10 kΩ this is 0.33 mA.

Rise time of an open line with capacitance $C$ is set by $\tau = RC$. From 10 % to 90 % takes about $2.2RC$; from 30 % to 70 % (the I2C bus definition) takes about $0.847RC$. For 10 kΩ and 100 pF, $\tau = 1$ µs.

| Choose | When |
|---|---|
| internal pull (STM32F446: typically about 40 kΩ, see datasheet DS10693) | buttons on short wires |
| external 1 kΩ to 10 kΩ | buses, long wires, noisy surroundings, level required during reset |
| external 47 kΩ to 1 MΩ | battery designs where the current matters and the line is quiet |

Use an external resistor on anything that must be safe while the microcontroller is in reset or unprogrammed, such as a MOSFET (metal-oxide-semiconductor field-effect transistor) gate.

## Pitfalls

- A floating input that "usually reads 0": it picks up noise and can change when you touch the board.
- Enabling the internal pull-up and an external pull-down, which makes a voltage divider near the threshold or wastes current.
- Relying on weak internal pulls for I2C (Inter-Integrated Circuit). Rise times are far too slow at normal bus speeds.
- Too small a resistor: the driver cannot pull the line to a valid low level.
- Forgetting that internal pulls are not active before firmware configures them.

## Related

- [[gpio-modes]]
- [[open-drain-vs-push-pull]]
- [[debouncing]]
- [[i2c-addressing-and-pullups]]
- [[rc-circuits-and-time-constants]]
- [[logic-families-and-thresholds]]
