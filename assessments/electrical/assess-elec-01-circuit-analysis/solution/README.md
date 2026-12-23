---
id: assess-elec-01-solutions
title: "Electrical 1 worked solutions"
type: doc
domain: electronics
tags: [assessment, solutions]
status: draft
updated: 2026-12-23
---

# Electrical 1 worked solutions (spoilers)

## Purpose

Worked marking scheme for the problem paper.

## What is here

| File | Content |
|---|---|
| `README.md` | Worked solutions |
| `p1.cir` ... `p7.cir` | ngspice netlists for the numbers |
| `test_answers.py` | Compares `../quiz.yaml` with the netlists |

## How to use it

Read after self-scoring. `python3 -m unittest -v test_answers` (needs ngspice and PyYAML).

## Prerequisites

A finished attempt.

## How it connects to the rest of Engineering OS

Each problem you missed becomes a flashcard or a re-study item in your monthly review.

## Status

Run on 2026-12-23 with ngspice 42. Models are ideal; `p7.cir` models the saturated transistor as
a 0.2 V source and the base junction as 0.7 V, so it checks arithmetic, not transistor physics.

## Problem 1

Currents leaving each node sum to zero (mA, kΩ, V):

- A: (V_A - 12)/2 + V_A/4 + (V_A - V_B)/3 = 0, so 13 V_A - 4 V_B = 72.
- B: (V_B - V_A)/3 + V_B/6 - 2 = 0, so -2 V_A + 3 V_B = 12.

V_A = 264/31 = **8.516 V**, V_B = 300/31 = **9.677 V**. Source current (12 - 8.516)/2k = 1.742 mA,
power **20.90 mW**. V_B is above V_A, so current flows from B to A (0.387 mA).

## Problem 2

V_th = 9 x 3/(1.5 + 3) = **6 V** (no current in R3 when open). R_th = 1 + 1.5 x 3/4.5 =
**2 kΩ**. 500 Ω load: 6/2500 = **2.4 mA**. Maximum at R_L = 2 kΩ: 36/(4 x 2000) = **4.5 mW**.
At that point half the power is lost in R_th; power supplies and voltage signals instead want
R_th much smaller than R_L.

## Problem 3

(a) 3.0 V. (b) 10k parallel 100k = 9.091k; V = 12 x 9.091/39.091 = **2.791 V**, error -6.98 %.
(c) 990.1 Ω; V = **2.978 V**, error -0.74 %. (d) 0.3 mA versus 3 mA. Options: buffer with an
op-amp (check its supply current and input range), switch the divider on only while sampling
(needs a transistor and settling time), or add a capacitor at the node so the ADC sampling charge
comes from it (only for slow signals, and it does not remove a DC resistive load).

## Problem 4

v(t) = 3.3 (1 - e^(-t/RC)), RC = 47 ms. (a) t = -47 ms x ln(1 - 2.0/3.3) = **43.8 ms**.
(b) 3.3/47k = **70.2 µA**. (c) C V^2/2 = **5.45 µJ**. (d) t = 47 ms x ln(3.3/0.8) = **66.6 ms**.
(e) A dip much shorter than the discharge time leaves the capacitor above the low threshold, so
the input never registers a reset although logic elsewhere may have been corrupted.

## Problem 5

H = 1/(1 + j f/fc), fc = 1/(2 pi R C) = **994.7 Hz**. At 10 kHz, |H| = 0.0990 = **-20.09 dB**,
phase **-84.3°**. With 10 kΩ load: DC gain 10/(10 + 1.6) = 0.862 (-1.29 dB); the capacitor sees
1.6k parallel 10k = 1.379k, so fc rises to 1154 Hz.

## Problem 6

(a) 3/8 mA = **375 Ω**. (b) **7.69 mA**, I^2 R = **23.1 mW**. (c) Gain **11**, output
**2.75 V**. (d) 3.3/11 = **0.300 V**. (e) 1 MHz/11 = **90.9 kHz**.

## Problem 7

(a) (5 - 0.2)/125 = **38.4 mA**. (b) I_B = 3.84 mA, R_B = 2.6/3.84 mA = **677 Ω**.
(c) **3.82 mA**. (d) 0.2 x 38.4 = **7.7 mW** (base-emitter adds 2.7 mW). (e) A diode across the
coil, cathode to +5 V: at turn-off the coil keeps its current flowing and, with no path, raises
the collector voltage until something breaks down. A base-to-ground resistor keeps the
transistor off while the pin floats at reset. Check the pin can source 3.8 mA.
