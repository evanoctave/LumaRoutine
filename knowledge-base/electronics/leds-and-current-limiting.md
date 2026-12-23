---
id: kb-leds-and-current-limiting
title: "LEDs and current limiting"
type: note
domain: electronics
tags: [electronics, led, gpio]
difficulty: 1
status: draft
prerequisites: [kb-diodes, kb-ohms-law-and-power]
next: [kb-bjt-as-a-switch, kb-mosfet-as-a-switch]
verified: false
updated: 2026-12-23
aliases: [LED resistor, current-limiting resistor]
sources: [tb-5-03-diodes-and-bjts]
---

# LEDs and current limiting

A light-emitting diode (LED) is a diode whose brightness follows its current. Its current rises steeply with voltage, so it must be driven by something that limits current: usually a series resistor, or a constant-current driver.

## Formula

$$R = \frac{V_{supply} - V_F}{I_F}$$

| LED colour | Typical forward voltage $V_F$ (check the datasheet) |
|---|---|
| Red | about 1.8 to 2.2 V |
| Blue, white, InGaN green | about 2.8 to 3.4 V |

Red LED at 3.3 V, $V_F = 2.0$ V, 5 mA: $R = 260$ Ω, use 270 Ω (4.8 mA, 6.3 mW in the resistor).

```c
#include <stdint.h>

/* Series resistor in ohms, rounded up. Returns 0 if there is no headroom. */
uint32_t led_resistor_ohms(uint32_t supply_mv, uint32_t vf_mv, uint32_t i_ua)
{
    if (supply_mv <= vf_mv || i_ua == 0u) {
        return 0u;
    }
    return (uint32_t)(((uint64_t)(supply_mv - vf_mv) * 1000u + i_ua - 1u) / i_ua);
}
```

## Wiring a GPIO pin

```
 active high:  PIN --[R]--|>|-- GND
 active low:   VDD --[R]--|>|-- PIN
```

In the active-low form the pin sinks the current and writing 0 lights the LED. Dim by [[pwm|pulse-width modulation]] above the flicker-visible range (a few hundred hertz or more).

## Pitfalls

- No resistor: the pin and LED are limited only by their internal resistance.
- Little headroom (white LED on 3.3 V): small changes in $V_F$ make large current changes, or the LED stays dim.
- Several LEDs in parallel on one resistor. The one with the lowest $V_F$ takes most of the current.
- Exceeding the per-pin or whole-chip current limit by lighting many LEDs; drive them through a transistor or driver.
- Ignoring reverse voltage: many LEDs tolerate only a few volts backwards.

Textbook: `tb-5-03-diodes-and-bjts`.

## Related

- [[diodes]]
- [[ohms-law-and-power]]
- [[gpio-modes]]
- [[pwm]]
- [[bjt-as-a-switch]]
- [[mosfet-as-a-switch]]
