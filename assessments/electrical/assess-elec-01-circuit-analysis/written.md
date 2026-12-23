---
id: assess-elec-01-paper
title: "Electrical 1 problem paper"
type: assessment
domain: electronics
tags: [assessment, circuits]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "numbers checked in solution/ with ngspice 42"
updated: 2026-12-23
---

# Electrical 1 problem paper

Components are ideal unless stated. Show the equation, then the substitution, then the result
with its unit. Give numbers to at least three significant figures.

## Problem 1: Nodal analysis

```
 12 V --[R1 2k]--+--[R3 3k]--+
                 A           B
              [R2 4k]     [R4 6k]     2 mA current source from ground INTO node B
                 |           |
                GND         GND
```

(a) V_A. (b) V_B. (c) Power delivered by the 12 V source. (d) Which way does current flow in R3,
and how can you tell without recomputing?

## Problem 2: Thevenin equivalent

A 9 V source feeds R1 = 1.5 kΩ to node X. R2 = 3 kΩ connects X to ground. R3 = 1 kΩ connects X
to the output terminal Y. The load goes from Y to ground.

(a) V_th and R_th at Y. (b) Current in a 500 Ω load. (c) The load resistance that takes maximum
power, and that power. (d) When is "maximum power transfer" the wrong design goal?

## Problem 3: Divider loading

A 12 V battery is sensed through R1 = 30 kΩ (top) and R2 = 10 kΩ (bottom). The ADC input is
modelled as 100 kΩ from the divider output to ground (a teaching model, not any real part).

(a) Unloaded output. (b) Loaded output and error in percent. (c) Repeat (b) with R1 = 3 kΩ and
R2 = 1 kΩ. (d) Current drawn from the battery in each design (ignore the ADC), and one way to get
both low error and low current.

## Problem 4: RC timing

A reset line is pulled to 3.3 V through 47 kΩ with 1 µF to ground, capacitor initially empty.
The input reads high above 2.0 V.

(a) Time from power-on until it reads high. (b) Initial charging current. (c) Energy stored when
fully charged. (d) The supply node then drops to 0 V (stays connected through the resistor). Time
for the capacitor to fall from 3.3 V to 0.8 V. (e) Why can a short power dip fail to reset this
circuit?

## Problem 5: Low-pass filter

R = 1.6 kΩ in series, C = 100 nF to ground, unloaded output.

(a) Cutoff frequency. (b) Gain in dB at 10 kHz. (c) Phase at 10 kHz. (d) What a 10 kΩ load does
to the passband gain and to the cutoff frequency (qualitatively and numerically).

## Problem 6: LED and op-amp

(a) An LED with a constant 2.0 V forward drop runs from 5 V. Resistor for 8 mA? (b) With the
nearest common value 390 Ω, current and resistor power. (c) An ideal non-inverting amplifier has
R_f = 47 kΩ and R_g = 4.7 kΩ. Gain, and output for 0.25 V in. (d) The output can swing 0 to
3.3 V. Largest input before clipping? (e) With a gain-bandwidth product of 1 MHz, estimate the
closed-loop bandwidth.

## Problem 7: Low-side transistor switch

A 125 Ω relay coil runs from 5 V, switched by an NPN transistor driven from a 3.3 V GPIO.
Take V_CE(sat) = 0.2 V, V_BE = 0.7 V, and a forced current gain I_C / I_B = 10.

(a) Collector current. (b) Base resistor. (c) Base current with 680 Ω. (d) Transistor collector
dissipation when on. (e) What else must be in this circuit, where, and why?
