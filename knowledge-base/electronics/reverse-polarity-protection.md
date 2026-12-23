---
id: kb-reverse-polarity-protection
title: Reverse-polarity protection
type: note
domain: electronics
tags: [protection, power, mosfet]
difficulty: 2
status: draft
prerequisites: [kb-diodes, kb-mosfet-as-a-switch]
next: []
verified: false
updated: 2026-12-23
aliases: [reverse battery protection]
sources: [tb-5-04-mosfets, tb-5-06-power-regulation]
---

# Reverse-polarity protection

Reverse-polarity protection prevents damage when a supply or battery is connected backwards. The choice trades simplicity against the voltage and power lost in normal operation.

## Essentials

| Method | Loss in normal use | Notes |
|---|---|---|
| Series diode | about 0.6 to 1 V times current | simplest |
| Series Schottky diode | lower drop, typically a few tenths of a volt | higher reverse leakage |
| P-channel MOSFET on the positive rail | $I^2 R_{DS(on)}$ | small loss, needs the right orientation |
| Fuse plus shunt diode to ground | almost none | sacrifices the fuse when reversed |

Example at 1 A: a 0.4 V Schottky dissipates 0.4 W; a 50 mΩ MOSFET dissipates 50 mW.

P-channel MOSFET circuit:

```
 BAT+ ---- D [P-FET] S ----+---- load +
                G          |
                |       (body diode points D to S)
 GND -----------+---------------- load -
```

Correct polarity: the body diode conducts first, the source rises, gate-to-source voltage $V_{GS}$ becomes about $-V_{BAT}$ and the channel turns on, shorting out the diode. Reversed: the body diode blocks and $V_{GS}$ cannot turn the channel on.

If the supply can exceed the gate rating, add a Zener diode from source to gate and a resistor from gate to ground.

## Pitfalls

- Installing the MOSFET with drain and source swapped: the body diode then passes reverse current.
- Exceeding the maximum $V_{GS}$ on a 12 V or 24 V system.
- Choosing $R_{DS(on)}$ from the headline figure when your gate voltage is lower than its test condition.
- Forgetting that this circuit does not block current flowing back into the battery or source once the channel is on.
- A series diode that eats the regulator's headroom on a nearly empty battery.

## Related

- [[diodes]]
- [[mosfet-as-a-switch]]
- [[zener-and-tvs-diodes]]
- [[battery-basics]]
- [[esd-protection]]
- [[margin-and-derating]]
