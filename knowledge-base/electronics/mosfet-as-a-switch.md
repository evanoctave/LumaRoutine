---
id: kb-mosfet-as-a-switch
title: "MOSFET as a switch"
type: note
domain: electronics
tags: [electronics, transistors, switching, power]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-h-bridges, kb-flyback-diodes-and-inductive-loads]
verified: false
updated: 2026-12-23
aliases: [MOSFET, low-side switch, logic-level MOSFET, RDS(on)]
sources: [tb-5-04-mosfets]
---

# MOSFET as a switch

A metal-oxide-semiconductor field-effect transistor (MOSFET) is switched by the gate-to-source voltage $V_{GS}$. The gate draws essentially no steady current but must be charged and discharged. On, the channel looks like a small resistance $R_{DS(on)}$.

## Low-side N-channel circuit

```
        V_LOAD
          |
        [load]
          |
          D
 PIN --[Rg]--+-- G   N-MOSFET
             |   S
          [Rpd]  |
             |   |
            GND GND
```

$R_g$ (tens to hundreds of ohms) limits edge current and ringing; $R_{pd}$ (for example 100 kΩ) keeps the gate off while the pin floats.

## Formulas

$$P_{cond} = I^2 R_{DS(on)} \qquad t_{sw} \approx \frac{Q_g}{I_{gate}} \qquad P_{sw} \approx \tfrac12 V I (t_r + t_f) f$$

$Q_g$ is total gate charge and $f$ the switching frequency. $t_{sw}$ from $Q_g$ is a rough estimate. Junction temperature: $T_J \approx T_A + P\,R_{\theta JA}$.

Example: 2 A through 50 mΩ dissipates 0.2 W.

## P-channel high side

Source to the positive rail; the gate is pulled below the source to turn on. If the rail exceeds the pin voltage, drive the gate with an N-channel stage and a pull-up to the source, and respect the maximum $V_{GS}$.

## Pitfalls

- Reading the threshold $V_{GS(th)}$ as "turns on at this voltage". It is where only a tiny test current flows. Require an $R_{DS(on)}$ specification at or below your actual gate drive (for a 3.3 V pin, 2.5 V).
- Forgetting the body diode: current can flow source to drain (N-channel) even when off.
- Using $R_{DS(on)}$ at 25 °C; it rises substantially when hot.
- Floating gate during reset or unplugged wiring.
- Slow pulse-width modulation edges from a weak pin into a large gate: high switching loss; use a gate driver.
- Gate is easily damaged by static discharge and by exceeding $V_{GS(max)}$.

Textbook: `tb-5-04-mosfets`.

## Related

- [[bjt-as-a-switch]]
- [[h-bridges]]
- [[flyback-diodes-and-inductive-loads]]
- [[pwm]]
- [[level-shifting]]
- [[reverse-polarity-protection]]
- [[reading-datasheets]]
