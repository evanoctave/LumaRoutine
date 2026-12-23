---
id: assess-elec-02-paper
title: "Electrical 2 problem paper"
type: assessment
domain: electronics
tags: [assessment, interfaces, power]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: "numbers checked in solution/"
updated: 2026-12-23
---

# Electrical 2 problem paper

Show equations and units. Every part parameter below is an assumption of this paper, not a claim
about a real component.

## Problem 1: I2C pull-ups

VDD = 3.3 V, bus capacitance 150 pF. Fast-mode limits: rise time (30 % to 70 % of VDD) at most
300 ns; a device must hold V_OL at most 0.4 V while sinking 3 mA.

(a) Smallest allowed pull-up. (b) Largest allowed pull-up. (c) Rise time with 4.7 kΩ, and your
verdict. (d) Two changes, other than the resistor, that would help a bus that misses rise time.

## Problem 2: UART baud error

The UART clock is 16 MHz, 16x oversampling, target 115200 baud, 8N1.

(a) Peripheral A divides by 16 x N with integer N only. Baud error in percent (signed).
(b) Peripheral B allows N in steps of 1/16. Error with the best N. (c) Time to send 64 bytes
back to back at exactly 115200. (d) The far end runs 2 % fast. Does A work? Justify with a
sampling budget.

## Problem 3: Level shifting

A 5 V push-pull output (zero output resistance) drives a 3.3 V input through a divider:
1.8 kΩ on top, 3.3 kΩ to ground. Input plus wiring capacitance is 15 pF.

(a) High level at the input. (b) 10 % to 90 % rise time. (c) Rise time with 180 kΩ / 330 kΩ, and
whether that passes a 1 MHz square wave. (d) Can a 3.3 V output drive a 5 V input whose V_IH is
0.7 x VDD? (e) Why is a resistor divider wrong for level-shifting SDA?

## Problem 4: Regulator heat

A linear regulator makes 3.3 V from 5.0 V for a 250 mA load; its quiescent current is 1 mA.
Junction-to-ambient resistance 100 °C/W, maximum junction 125 °C, ambient 60 °C.

(a) Dissipation. (b) Junction temperature. (c) Maximum load current at this ambient. (d) The
input becomes 12 V. What happens, and what is the input current of a 90 % efficient buck
converter that replaces it?

## Problem 5: Battery life

A node draws 80 mA for 1.5 s every 60 s and 40 µA otherwise. The regulator adds 55 µA all the
time. Cell: 2000 mAh, of which you may count 80 %.

(a) Average current. (b) Life in days. (c) Which single change roughly doubles life: halving the
active time or halving the sleep current? Show it. (d) Name two effects this estimate ignores.

## Problem 6: Holding up a rail

A load steps by 200 mA for 50 µs and the regulator does not respond in that time. The rail may
dip at most 100 mV. The capacitor's ESR is 0.1 Ω.

(a) Minimum capacitance. (b) The chosen ceramic type loses half its capacitance at this DC bias.
What nominal value do you fit? (c) What do small capacitors at each supply pin do that this one
cannot?

## Problem 7: Inductive load

A relay coil is 70 Ω and 100 mH, on 5 V, switched by a low-side transistor.

(a) Energy stored when on. (b) With a flyback diode (constant 0.7 V drop), time for the coil
current to reach zero after turn-off. (c) What limits the voltage without the diode, and what is
the cost of the diode to release time and how can it be reduced?
