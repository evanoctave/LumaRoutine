---
id: kb-diodes
title: "Diodes"
type: note
domain: electronics
tags: [electronics, semiconductors, protection]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-zener-and-tvs-diodes, kb-leds-and-current-limiting]
verified: false
updated: 2026-12-23
aliases: [rectifier diode, Schottky diode, forward voltage]
sources: [tb-5-03-diodes-and-bjts]
---

# Diodes

A diode conducts readily from anode to cathode once forward-biased and blocks in reverse, up to a rated voltage. It is used to steer current, rectify, protect against reverse polarity and clamp voltages. The cathode is the end marked with a band.

## Behaviour

```
 anode (A) ---|>|--- cathode (K, banded)
```

Ideal-diode equation (forward bias, $V_T = kT/q \approx 25.9$ mV at 300 K, $n$ between 1 and 2):

$$I = I_S\left(e^{V/(nV_T)} - 1\right)$$

Design approximation: a fixed forward drop $V_F$ when on, open when off.

| Type | Typical $V_F$ at moderate current | Trade-off |
|---|---|---|
| Silicon PN | 0.6 to 1 V | low leakage, slow reverse recovery in rectifier grades |
| Schottky | 0.2 to 0.5 V | fast and low drop, much more reverse leakage |

$V_F$ rises with current and falls by roughly 2 mV per kelvin in silicon.

## Ratings to check

Peak repetitive reverse voltage, average forward current, surge current, reverse recovery time, leakage at your temperature, and power $P \approx V_F I_F$.

## Pitfalls

- Connecting a diode across a supply with no resistance to limit current.
- Treating $V_F$ as a constant 0.7 V in a low-voltage rail: a series diode takes a large share of 3.3 V, and more at high current.
- Using a slow rectifier in a switching converter or fast flyback path.
- Ignoring Schottky leakage, which grows strongly with temperature and can upset high-impedance nodes or cause thermal runaway.
- Forgetting that a transistor package may contain a diode you did not draw: a metal-oxide-semiconductor field-effect transistor (MOSFET) has a body diode that conducts in one direction regardless of the gate ([[mosfet-as-a-switch]]).
- Reading the band as the anode.

Textbook: `tb-5-03-diodes-and-bjts`.

## Related

- [[zener-and-tvs-diodes]]
- [[leds-and-current-limiting]]
- [[flyback-diodes-and-inductive-loads]]
- [[reverse-polarity-protection]]
- [[mosfet-as-a-switch]]
- [[multimeter-usage]]
