---
id: kb-heisenbugs
title: "Heisenbugs"
type: note
domain: debugging
tags: [debugging, timing, concurrency]
difficulty: 3
status: draft
prerequisites: [kb-debugging-method]
next: [kb-thread-sanitizer-output]
verified: false
updated: 2026-12-23
aliases: [intermittent bug, Heisenbug]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Heisenbugs

A heisenbug is a defect that changes or vanishes when you try to observe it: adding a print, attaching a debugger or lowering the optimization level makes the failure go away. The observation is not magic. It changed timing, memory layout or the generated code, and the bug depends on one of those.

| Disappears when you... | What changed | Suspects |
|---|---|---|
| add a print or log line | Timing; stack contents; the compiler can no longer cache a value | [[race-conditions]], uninitialized variable, missing [[volatile-keyword]] |
| build with `-O0` | Code generation | [[undefined-behavior]], missing `volatile`, strict aliasing |
| attach a debugger | Timing; peripherals keep running while halted; debug clocks stay on | Timeouts, watchdog, sleep modes |
| add an unrelated variable | Memory layout | [[memory-corruption-symptoms]] |
| power from another supply | Voltage, noise, ground | Decoupling, brown-out, floating input |

## Approach

1. **Measure the rate** first (failures per 1000 runs). Without it you cannot tell whether a change helped.
2. **Observe without perturbing**: toggle a pin and capture it with a [[logic-analyzer-basics|logic analyzer]]; log into a RAM ring buffer and dump it after the failure; keep counters.
3. **Amplify**: loop the test, add load, inject random delays at suspected race windows, raise interrupt rates.
4. **Use detectors** that do not need the failure to occur visibly: [[thread-sanitizer-output]], [[address-sanitizer-output]], [[static-analysis-tools]].

How many clean runs mean fixed? If each run fails independently with probability $p$, the chance of $n$ clean runs with the bug still present is $(1-p)^n$. For 95 % confidence you need $n \ge \ln 0.05 / \ln(1-p)$, about $3/p$ for small $p$. At $p = 0.01$ that is 299 runs.

## Pitfalls

- Keeping the print statement as the "fix". It will break again with the next compiler or clock change.
- Declaring victory after a handful of clean runs.
- Using `volatile` to repair a data race: it gives no atomicity or ordering between threads ([[atomic-operations-and-barriers]]).
- Ignoring hardware: a marginal signal looks exactly like a software race.

## Related

- [[debugging-method]]
- [[printf-debugging-and-logging]]
- [[race-conditions]]
- [[minimal-reproducible-examples]]
- [[procedure-debug-timing-jitter]]
