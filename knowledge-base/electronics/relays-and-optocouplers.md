---
id: kb-relays-and-optocouplers
title: Relays and optocouplers
type: note
domain: electronics
tags: [isolation, switching, relay]
difficulty: 2
status: draft
prerequisites: [kb-leds-and-current-limiting, kb-flyback-diodes-and-inductive-loads]
next: []
verified: false
updated: 2026-12-23
aliases: [optoisolator, photocoupler]
sources: [tb-5-03-diodes-and-bjts, tb-5-08-analog-digital-interfacing]
---

# Relays and optocouplers

A relay is a mechanical switch operated by a coil; an optocoupler is a light-emitting diode (LED) shining on a light-sensitive transistor inside one package. Both pass a command or signal across an isolation barrier, so the two sides need no electrical connection.

## Essentials

| | Relay (electromechanical) | Optocoupler |
|---|---|---|
| Switches | power loads, AC or DC | logic-level signals |
| Speed | milliseconds, contact bounce | microseconds or faster, part-dependent |
| Wear | contacts and mechanics | LED output degrades over years |

AC and DC are alternating and direct current. A solid-state relay is an isolated semiconductor switch; it leaks some current when off.

Optocoupler design uses the current transfer ratio $\mathrm{CTR} = I_C / I_F$ (output collector current over LED forward current). Example: a 3.3 kΩ pull-up to 3.3 V needs 1 mA to pull low. With an assumed minimum CTR of 50 %, $I_F$ must be at least 2 mA; design for about 5 mA. With a 3.3 V drive and assumed 1.2 V LED drop, 390 Ω gives 5.4 mA.

A relay coil usually needs a transistor driver and a flyback diode; a microcontroller pin cannot supply it directly. Compare coil current $V/R_{coil}$ with the pin rating.

## Pitfalls

- Joining the two grounds, which removes the isolation.
- Designing on typical CTR; use the minimum, then allow for temperature and ageing.
- Too large an output pull-up or too small: slow edges in one case, output never reaching a valid low in the other.
- Using the AC contact rating for a DC load. DC arcs do not extinguish at a zero crossing.
- Ignoring the minimum contact current for low-level signals.
- Wiring mains voltage on a breadboard or a home-made board without the required creepage and clearance distances and enclosure. Use a certified module or do not do it.

## Related

- [[flyback-diodes-and-inductive-loads]]
- [[leds-and-current-limiting]]
- [[bjt-as-a-switch]]
- [[diodes]]
- [[debouncing]]
- [[grounding-and-return-paths]]
