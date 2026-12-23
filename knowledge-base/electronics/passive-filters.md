---
id: kb-passive-filters
title: "Passive filters"
type: note
domain: electronics
tags: [electronics, filters, analog, signal]
difficulty: 2
status: draft
prerequisites: [kb-rc-circuits-and-time-constants, kb-impedance-and-reactance]
next: [kb-adc-front-ends]
verified: false
updated: 2026-12-23
aliases: [RC low-pass, RC high-pass, cutoff frequency, LC filter]
sources: [tb-5-02-transient-and-ac-analysis]
---

# Passive filters

A passive filter uses only resistors, capacitors and inductors to pass some frequencies and attenuate others. The cutoff $f_c$ is where the output amplitude is $1/\sqrt{2}$ of the passband value (-3 dB, half power).

## First-order RC

```
 low-pass:  in --[R]--+-- out     high-pass:  in --||--+-- out
                      |                            C   |
                     === C                            [R]
                      |                                |
                     GND                              GND
```

$$f_c = \frac{1}{2\pi RC} \qquad |H_{LP}| = \frac{1}{\sqrt{1+(f/f_c)^2}} \qquad |H_{HP}| = \frac{f/f_c}{\sqrt{1+(f/f_c)^2}}$$

Each first-order section rolls off at 20 dB per decade (about 6 dB per octave) well past cutoff. Phase shift at $f_c$ is 45°.

Example: 1 kΩ and 100 nF give $f_c = 1.59$ kHz. A low-pass at $10 f_c$ passes about 10 % (-20 dB).

A second-order LC low-pass rolls off at 40 dB per decade with $f_0 = 1/(2\pi\sqrt{LC})$, and peaks near $f_0$ unless damped.

## Choosing values

Make R much larger than the source resistance and much smaller than the load resistance; otherwise include them in the calculation.

## Pitfalls

- Cascading two identical RC stages without a buffer and expecting the same $f_c$: the second loads the first, and the combined -3 dB point is much lower than one stage's.
- Expecting a sharp edge. A first-order filter is gentle; an anti-aliasing filter must be set well below half the sample rate to achieve much attenuation there ([[sampling-and-aliasing]]).
- Ignoring the added delay inside a control loop.
- Treating parts as ideal at high frequency: capacitor inductance and layout let noise bypass the filter.
- Using X7R ceramics where the cutoff must be accurate.

Textbook: `tb-5-02-transient-and-ac-analysis`.

## Related

- [[rc-circuits-and-time-constants]]
- [[impedance-and-reactance]]
- [[decibels]]
- [[bode-plots]]
- [[sampling-and-aliasing]]
- [[adc-front-ends]]
- [[digital-filters-fir-iir]]
- [[snippet-iir-low-pass]]
