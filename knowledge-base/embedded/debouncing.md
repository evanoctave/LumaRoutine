---
id: kb-debouncing
title: "Debouncing"
type: note
domain: embedded
tags: [embedded, gpio, input]
difficulty: 2
status: draft
prerequisites: [kb-pull-up-pull-down-resistors]
next: [kb-state-machines]
verified: false
updated: 2026-12-23
aliases: [switch bounce]
sources: [tb-4-04-gpio]
---

# Debouncing

Debouncing turns the burst of rapid transitions that a mechanical contact produces when it opens or closes into one clean state change.

## Essentials

```
raw    ‾‾‾‾‾|_|‾|__|‾|________________
clean  ‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾|___________
                          ^ accepted after N equal samples
```

Bounce usually lasts milliseconds, but it depends on the switch: measure yours with an oscilloscope. Sample at a fixed period and require `N` consecutive samples that disagree with the current state.

```c
#include <stdbool.h>
#include <stdint.h>

#define STABLE_SAMPLES 5u   /* 5 samples at 2 ms = 10 ms */

struct debounce {
    bool state;
    uint8_t count;
};

/* Call at a fixed rate. Returns true when the debounced state changes. */
bool debounce_update(struct debounce *d, bool raw)
{
    if (raw == d->state) {
        d->count = 0;
        return false;
    }
    if (++d->count < STABLE_SAMPLES) {
        return false;
    }
    d->state = raw;
    d->count = 0;
    return true;
}
```

Hardware alternative: an RC (resistor-capacitor) filter feeding a Schmitt-trigger input, which has separate rising and falling thresholds.

## Pitfalls

- Attaching an edge interrupt directly to a button and counting one event per edge.
- Blocking delays inside the interrupt service routine to wait out the bounce.
- Sampling so slowly that short presses vanish, or so long a window that the button feels sluggish.
- Forgetting to initialise the state to the released level, which creates a phantom press at boot.
- A large capacitor straight across the contact: the discharge current on closing wears it. Add a series resistor.
- Filtering a signal that is not mechanical (an encoder at speed) with button timing and losing counts.

## Related

- [[snippet-debounce-counter]]
- [[pull-up-pull-down-resistors]]
- [[comparators-and-hysteresis]]
- [[interrupts-vs-polling]]
- [[encoders-and-odometry]]
- [[oscilloscope-basics]]
