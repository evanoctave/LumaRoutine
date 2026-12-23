---
id: kb-level-shifting
title: Level shifting
type: note
domain: electronics
tags: [interfacing, logic-levels, i2c]
difficulty: 2
status: draft
prerequisites: [kb-logic-families-and-thresholds]
next: []
verified: false
updated: 2026-12-23
aliases: [level translator, voltage translation]
sources: [tb-5-08-analog-digital-interfacing]
---

# Level shifting

Level shifting converts a digital signal between two voltage domains so that each receiver sees valid logic levels and no pin is driven above its rating. The right circuit depends on direction (one-way or two-way), output type (push-pull or open-drain) and speed.

## Essentials

| Situation | Usual solution |
|---|---|
| High to low, slow, one-way | resistor divider |
| Low to high, receiver has TTL thresholds | direct connection (check VIH) |
| Low to high, CMOS thresholds | buffer with TTL-compatible inputs (74HCT type) |
| Open-drain bus such as I2C | N-channel MOSFET per line with pull-ups on both sides |
| Fast or many lines | dedicated translator IC (integrated circuit) |

Divider from 5 V to 3.3 V with 1 kΩ in series and 2 kΩ to ground: $5 \times 2/3 = 3.33$ V. Its speed is set by the source resistance (the two in parallel) and the input capacitance: with 10 kΩ and 20 kΩ into an assumed 20 pF, $\tau = 6.7\,\text{k}\Omega \times 20\,\text{pF} \approx 133$ ns.

Bidirectional MOSFET shifter, one line:

```
 3V3 --+------+           +------ 5V
       Rp     | gate      Rp
       |    __|__         |
 LOW --+---S     D--------+--- HIGH
```

Either side pulling low turns the channel or body diode on and takes the other side low; released, each pull-up restores its own side. The MOSFET's gate threshold must be well below the lower supply. NXP application note AN10441 describes this circuit.

## Pitfalls

- Using a divider or MOSFET shifter for a fast push-pull clock without checking the rise time.
- Using an auto-direction translator on I2C that was designed for push-pull signals, or one fighting strong external pull-ups.
- Forgetting a common ground between the two domains.
- Ignoring power sequencing: one side powered, the other not.
- A MOSFET installed with source and drain swapped, so the body diode conducts permanently.

## Related

- [[logic-families-and-thresholds]]
- [[voltage-dividers]]
- [[open-drain-vs-push-pull]]
- [[i2c-addressing-and-pullups]]
- [[mosfet-as-a-switch]]
- [[rs-232-vs-ttl]]
