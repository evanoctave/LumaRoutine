---
id: kb-bjt-as-a-switch
title: "BJT as a switch"
type: note
domain: electronics
tags: [electronics, transistors, switching]
difficulty: 2
status: draft
prerequisites: [kb-diodes, kb-ohms-law-and-power]
next: [kb-mosfet-as-a-switch, kb-flyback-diodes-and-inductive-loads]
verified: false
updated: 2026-12-23
aliases: [bipolar junction transistor, NPN switch, saturation]
sources: [tb-5-03-diodes-and-bjts]
---

# BJT as a switch

A bipolar junction transistor (BJT) lets a small base current control a larger collector current. As a switch it is driven either fully off (cut-off) or hard on (saturation), so a logic pin can control a load that needs more current or voltage than the pin provides.

## Low-side NPN circuit

```
        V_LOAD
          |
        [load]
          |
          C
 PIN --[Rb]-- B   NPN
          E
          |
         GND
```

## Design steps

1. Load current $I_C$.
2. Choose a forced gain $I_C/I_B$ of about 10 to guarantee saturation; do not use the datasheet's typical current gain $h_{FE}$.
3. $R_B = (V_{OH} - V_{BE})/I_B$, with $V_{BE} \approx 0.7$ to 0.9 V when saturated.
4. Check pin current, $V_{CE(sat)}$, and power $P \approx V_{CE(sat)} I_C + V_{BE} I_B$.

Example: 100 mA load, 3.3 V pin, $I_B = 10$ mA, $V_{BE} = 0.8$ V gives $R_B = 250$ Ω; use 240 Ω (10.4 mA). Confirm the pin may source that much.

A PNP transistor switches the high side: the base is pulled below the emitter to turn it on.

## Pitfalls

- No base resistor: the base-emitter junction is a diode and will draw destructive current.
- Base floating while the microcontroller is in reset. Add a resistor (for example 10 kΩ to 100 kΩ) from base to emitter.
- Designing from typical $h_{FE}$: the transistor stays in the linear region and overheats on some units or at low temperature.
- Inductive load without a flyback path ([[flyback-diodes-and-inductive-loads]]).
- Driving a high-side PNP powered from a higher voltage directly from a low-voltage pin: it can never turn off and may damage the pin; add an NPN stage.
- Slow turn-off from deep saturation (stored charge) at high switching frequencies.

Textbook: `tb-5-03-diodes-and-bjts`.

## Related

- [[mosfet-as-a-switch]]
- [[diodes]]
- [[flyback-diodes-and-inductive-loads]]
- [[open-drain-vs-push-pull]]
- [[relays-and-optocouplers]]
- [[gpio-modes]]
