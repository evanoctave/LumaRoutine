---
id: tb-4-04-gpio-lab-notes
title: "GPIO lab — reference solution notes"
type: doc
domain: embedded
tags: [gpio, lab, solutions]
status: draft
updated: 2026-12-22
---

# Reference solution notes

Read this only after your own version passes, or after a serious attempt. `make test` here runs
the lab's unchanged tests against `src/` and `include/`.

## Task A: `src/pins.c`

Three passes, and their separation is the design:

1. **Validate everything, touch nothing.** A 16-bit "seen" mask per port finds duplicates without
   allocation, and collects the clock bits on the way.
2. **Clocks.** OR the collected bits into `RCC_AHB1ENR`, then read it back.
3. **Per pin, mode last.** Latch (`BSRR`), `OTYPER`, `OSPEEDR`, `PUPDR`, `AFR`, then `MODER`.
   While `MODER` is still "input" nothing that was written before can drive the pad. Writing
   `MODER` earlier breaks R5 (wrong AF for an instant), R6 (old latch value on the pad) or R7
   (push-pull for an instant on a shared line).

The per-field updates are read-modify-writes and therefore not interrupt safe. The intended use is
start-up code, before interrupts that configure pins are enabled.

One limit: reconfiguring a pin that is *already* driving is not glitch-free in every transition
(for example open-drain output to push-pull alternate function passes through the old latch value
with the new output type). A driver that must do that needs a defined intermediate state.

## Task B: `src/button.c`

State: the debounced level, whether a candidate change is being timed, and when it started. Any
sample that agrees with the debounced level cancels the candidate, which is what makes bounce
restart the clock. The first disagreeing sample starts the clock and falls through to the time
test, so a time of zero accepts that very sample (B8) without a special case. Elapsed time is
`(uint32_t)(now - since)`, correct across the counter wrap.

A sampled debouncer only knows the levels at the instants it is called. "Continuously pressed"
means "at every sample": if `button_update` is called every 30 ms with a 20 ms time, two samples
decide, and whatever happened between them is invisible.

## Task C: `src/app.c`

The pin table is `static const` (flash on a target). The return value of `pins_apply` is ignored
because the table is a constant covered by the tests; with a table built at run time it must be
checked. Toggling on the **press** event, not on the level, gives one action per press.
