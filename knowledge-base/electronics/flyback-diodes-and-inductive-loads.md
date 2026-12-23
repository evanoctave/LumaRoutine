---
id: kb-flyback-diodes-and-inductive-loads
title: Flyback diodes and inductive loads
type: note
domain: electronics
tags: [inductive-load, protection, diode]
difficulty: 2
status: draft
prerequisites: [kb-inductors, kb-mosfet-as-a-switch]
next: [kb-h-bridges]
verified: false
updated: 2026-12-23
aliases: [freewheeling diode, snubber diode, inductive kickback]
sources: [tb-5-04-mosfets, tb-7-02-motors-actuators-and-drivers]
---

# Flyback diodes and inductive loads

Coils in relays, solenoids and motors resist changes in current. When the switch driving one opens, the coil raises its voltage until current finds a path, easily exceeding the transistor's rating. A flyback diode across the coil provides that path so the current circulates and decays.

## Essentials

$$v = L\frac{di}{dt} \qquad E = \tfrac12 L I^2$$

```
 +V ---+---------+
       |         |
     coil      diode   (cathode to +V, so it is off in normal drive)
       |         |
       +---------+
       |
    switch (MOSFET or BJT)
       |
      GND
```

BJT means bipolar junction transistor.

With coil resistance $R$, initial current $I_0$ and clamp voltage $V_c$ opposing the current, it reaches zero after

$$t = \frac{L}{R}\ln\left(1 + \frac{I_0 R}{V_c}\right)$$

Illustrative coil (100 mH, 70 Ω, 5 V drive, so 71 mA and 0.26 mJ): a plain diode ($V_c = 0.7$ V) takes about 3.0 ms; adding a Zener in series for $V_c = 24.7$ V takes about 0.26 ms. The switch must then withstand the supply plus $V_c$.

Diode choice: current rating at least the coil current, reverse voltage above the supply with margin. Under pulse-width modulation (PWM) use a fast or Schottky diode and check its average current.

## Pitfalls

- Omitting the diode because the circuit worked a few times.
- Fitting it backwards, which shorts the supply when the switch closes.
- Placing it far from the switch and coil, leaving a large noisy loop.
- Slow release of a relay or valve caused by a plain diode, when a higher clamp voltage is needed.
- A motor needs more than one diode in a bridge: each direction of current needs a return path.
- Relying on a MOSFET body diode, which is across the switch, not across the coil.

## Related

- [[inductors]]
- [[diodes]]
- [[zener-and-tvs-diodes]]
- [[mosfet-as-a-switch]]
- [[bjt-as-a-switch]]
- [[relays-and-optocouplers]]
- [[h-bridges]]
