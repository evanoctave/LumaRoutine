---
id: assess-elec-02-solutions
title: "Electrical 2 worked solutions"
type: doc
domain: electronics
tags: [assessment, solutions]
status: draft
updated: 2026-12-23
---

# Electrical 2 worked solutions (spoilers)

## Purpose

Worked marking scheme.

## What is here

| File | Content |
|---|---|
| `README.md` | Worked solutions |
| `e1.cir`, `e3.cir`, `e5.cir`, `e6.cir`, `e7.cir` | ngspice netlists |
| `test_answers.py` | Compares `../quiz.yaml` with netlists and arithmetic |

## How to use it

Read after self-scoring. `python3 -m unittest -v test_answers` (needs ngspice and PyYAML).

## Prerequisites

A finished attempt.

## How it connects to the rest of Engineering OS

Reuse these calculations as the electrical checklist of your own design documents.

## Status

Run on 2026-12-23 with ngspice 42. Problems 2 and 4 are arithmetic only. The I2C limits are
quoted from memory of the NXP I2C-bus specification (UM10204); compare with the document before
designing with them.

## Problem 1

(a) R_min = (3.3 - 0.4)/3 mA = **967 Ω**. (b) A rising RC edge crosses 30 % at RC ln(1/0.7) and
70 % at RC ln(1/0.3), so t_r = RC ln(7/3) = 0.8473 RC and R_max = 300 ns/(0.8473 x 150 pF) =
**2.36 kΩ**. (c) **597 ns**, fails. Choose 1.5 k to 2.2 k. (d) See rubric.

## Problem 2

(a) 16e6/(16 x 115200) = 8.68, N = 9, 111111 baud, **-3.55 %**. (b) N = 139/16 = 8.6875,
115108 baud, **-0.079 %**. (c) 64 x 10/115200 = **5.556 ms**. (d) The stop bit is sampled 9.5
bit times after the start edge, so relative error must stay under 0.5/9.5 = 5.26 % even for an
ideal receiver. 5.55 % exceeds it: do not ship. Start-edge quantisation and slow edges shrink the
budget further.

## Problem 3

(a) **3.235 V**. (b) R_th = 1.165 kΩ, tau = 17.5 ns, t_r = ln 9 x tau = **38.4 ns**.
(c) **3.84 µs**; a 1 MHz square wave is high for 0.5 µs, so the input never gets close. (d) Needs
3.5 V: not guaranteed. Use a level translator, or a 5 V buffer whose input threshold accepts
3.3 V.

## Problem 4

(a) **0.430 W**. (b) **103 °C**. (c) (125 - 60)/100 = 0.65 W; (0.65 - 0.005)/1.7 = **379 mA**;
leave margin in a real design. (d) 2.19 W, about 279 °C on paper: thermal shutdown or damage.
Buck input 0.825/0.9 = 0.917 W, **76.4 mA**.

## Problem 5

(a) (80 x 1.5 + 0.040 x 58.5)/60 + 0.055 = **2.094 mA**. (b) 1600/2.094 = 764 h = **31.8 days**.
(c) Half the active time: 1.09 mA, 60.9 days. Half the sleep current: 2.07 mA, 32.1 days. The
active burst dominates; measure before optimising sleep.

## Problem 6

(a) 0.2 A x 0.1 Ω = 20 mV; C = 0.2 x 50 µs/0.08 V = **125 µF**. (b) At least 250 µF nominal,
more with tolerance and temperature. (c) They supply nanosecond edges through a short,
low-inductance loop at the pin.

## Problem 7

(a) I = 71.4 mA, **255 µJ**. (b) L di/dt = -(iR + 0.7); i reaches zero at
(L/R) ln(1 + 5/0.7) = **3.0 ms**. (c) Without a diode the voltage rises until the transistor
breaks down or parasitic capacitance absorbs the energy (L di/dt for a 1 µs interruption would
be about 7 kV). The diode slows release; a series zener or resistor raises the decay voltage,
which the transistor must be rated to withstand.
