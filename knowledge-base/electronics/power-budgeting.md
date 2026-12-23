---
id: kb-power-budgeting
title: Power budgeting
type: note
domain: electronics
tags: [power, battery, low-power]
difficulty: 2
status: draft
prerequisites: [kb-ohms-law-and-power]
next: [kb-battery-basics]
verified: false
updated: 2026-12-23
aliases: [power budget, current budget]
sources: [tb-4-25-low-power-design, tb-5-06-power-regulation]
---

# Power budgeting

A power budget is a table of every load on every supply rail, with its current in each operating state and the fraction of time spent there. It answers two questions before hardware exists: can each regulator supply the worst case, and how long will the battery last.

## Essentials

Size regulators on **peak** current (all loads that can be on together). Size batteries on **average** current:

$$I_{avg} = \sum_k I_k \frac{t_k}{T} \qquad t_{life} \approx \frac{C_{usable}}{I_{avg}}$$

To move a load across a switching regulator, convert through power: $I_{IN} = V_{OUT} I_{OUT} / (\eta V_{IN})$, where $\eta$ is efficiency. A linear regulator passes current straight through: $I_{IN} \approx I_{OUT} + I_Q$.

Made-up example, 10 s period:

| State | Current | Time | Charge |
|---|---|---|---|
| Sleep | 0.02 mA | 9.89 s | 0.198 mA·s |
| Sample | 10 mA | 0.10 s | 1.000 mA·s |
| Radio | 100 mA | 0.01 s | 1.000 mA·s |

Average is 0.22 mA; 1000 mAh usable lasts about 4550 h.

```c
#include <stddef.h>
#include <stdint.h>

struct load_state { uint32_t current_ua; uint32_t time_ms; };

/* Time-weighted average in microamps; 0 if the period is empty. */
uint32_t average_current_ua(const struct load_state *s, size_t n)
{
    uint64_t charge = 0, period = 0;
    for (size_t i = 0; i < n; i++) {
        charge += (uint64_t)s[i].current_ua * s[i].time_ms;
        period += s[i].time_ms;
    }
    return period ? (uint32_t)(charge / period) : 0u;
}
```

## Pitfalls

- Budgeting with typical figures only. Use datasheet maxima for regulator sizing.
- Forgetting always-on leakage: regulator $I_Q$, voltage dividers, pull-ups held low, power LEDs, sensor modules with their own regulator.
- Using the battery's label capacity as usable capacity; cutoff voltage, temperature, ageing and pulse load reduce it.
- Ignoring inrush and radio bursts, which can trip brown-out reset although the average is tiny.
- Never measuring. A multimeter's averaging and burden voltage can hide or disturb microamp-to-milliamp pulses.

## Related

- [[low-power-modes]]
- [[battery-basics]]
- [[linear-voltage-regulators]]
- [[switching-regulators]]
- [[brown-out-detection]]
- [[multimeter-usage]]
