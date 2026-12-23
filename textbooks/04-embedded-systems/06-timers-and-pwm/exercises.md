---
id: tb-4-06-timers-and-pwm-exercises
title: "Timers and PWM: exercises"
type: doc
domain: embedded
tags: [timers, pwm, exercises]
status: draft
updated: 2026-12-22
---

# Exercises: Timers and PWM

Work on paper first. Solutions are kept apart in `solutions/`. Stars mark difficulty.

## 1. Clock tree to registers ★

An STM32F446 runs with HCLK = 168 MHz, APB1 prescaler 4, APB2 prescaler 2, `TIMPRE = 0`.

1. What are the input clocks of TIM3 and TIM1?
2. Choose `PSC` and `ARR` so that TIM3 counts microseconds and raises an update every 10 ms.
3. `TIMPRE` is then set and nothing else changes. What is TIM3's update rate now?

## 2. Four channels, one counter ★

A timer counts up with `ARR = 7`. Channel 1: PWM mode 1, `CCR1 = 2`. Channel 2: PWM mode 2, `CCR2 = 2`. Channel 3: mode 1, `CCR3 = 8`. Channel 4: mode 1, `CCR4 = 0`.

1. Draw two periods of all four outputs (active-high) and give each duty cycle.
2. The counter is switched to center-aligned mode, registers unchanged. Give channel 1's duty cycle and the new frequency relative to the old one.

## 3. The flag that disappeared ★★

A handler on TIM3 serves update and capture on channel 1. It contains:

```c
if (TIM3->SR & TIM_SR_UIF) {
    TIM3->SR &= ~TIM_SR_UIF;
    overflows++;
}
```

About once an hour one captured edge is never processed. Give the exact interleaving of hardware and software steps that causes it, and fix the line. Then say whether the same style of write is safe on `CR1` and why.

## 4. Predict the output ★★

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    const uint32_t start = 0xFFFFFF00u, timeout = 0x200u;
    const uint32_t nows[] = { 0xFFFFFF80u, 0x00000050u, 0x00000100u };
    for (int i = 0; i < 3; i++) {
        printf("%d %d\n", nows[i] >= start + timeout, nows[i] - start >= timeout);
    }
    const uint16_t s16 = 65530u, n16 = 5u;
    printf("%d %d\n", n16 - s16 >= 10, (uint16_t)(n16 - s16) >= 10);
    return 0;
}
```

State all four lines, explain each, and only then compile it.

## 5. Bring-up review ★★

This code should interrupt once per second on a board running at the 16 MHz reset clock. Nothing happens, and after the first problem is fixed a second and third appear. Find every defect and describe the symptom each would cause on its own.

```c
void timer_init(void)
{
    TIM2->PSC  = 16000;
    TIM2->ARR  = 1000;
    TIM2->DIER = TIM_DIER_UIE;
    TIM2->CR1  = TIM_CR1_CEN;
}

void TIM2_IRQHandler(void)
{
    g_seconds++;          /* uint32_t g_seconds; read by main in: while (g_seconds < 5) {} */
}
```

## 6. Frequency and resolution budget ★★

A motor driver needs PWM of at least 20 kHz with at least 11 bits of duty resolution. The timer clock is 90 MHz.

1. Is the requirement met edge-aligned? Center-aligned? Give register values.
2. For each alignment, what is the highest PWM frequency that still gives 2048 non-zero duty levels?

## 7. Frequency meter (implementation) ★★★

Write the logic of an input-capture period meter, testable on a host, for a free-running 16-bit counter at 1 MHz. Provide functions that the interrupt handler would call for "update event counted" and "capture with value `ccr`, update flag pending or not". The capture function reports the period in counts once two edges have been seen. Handle periods of many counter wraps and the case where capture and update are pending together. Add a way to detect that the signal has stopped (no edge for 2 s) and make sure the first edge afterwards does not report a bogus period. Write tests.

## 8. The slow scheduler (debugging) ★★★

```c
if (now_ms - last >= 1000u) {
    last = now_ms;
    report();
}
```

The main loop reaches this test at irregular intervals of up to 7 ms. A server receiving the reports sees fewer than 3600 per hour.

1. Explain why and bound the number missing per hour.
2. Fix it. Your fix must also behave sensibly after the loop has been blocked for 10 s.

## 9. Oscillator budget ★★★

A battery data logger timestamps samples from a timer and is synchronised to a PC once a week.

1. What is the worst error after a week with a 1 % oscillator? With a 20 ppm crystal?
2. The requirement is 5 s per week. What tolerance is needed, and name two ways to reach it.
3. A colleague proves the accuracy by comparing TIM2 with SysTick. What does the comparison show?

## 10. 64-bit microseconds (implementation) ★★★

TIM2 counts microseconds with `ARR = 0xFFFFFFFF`, and its update handler increments `volatile uint32_t high`. Write `uint64_t micros64(void)` that is correct when called from the main loop, from a handler with higher priority than TIM2, or with interrupts masked (for less than a counter half-period). Make register and variable reads replaceable so that a host test can force every race. Show the test that fails for the naive `((uint64_t)high << 32) | TIM2->CNT`.

## 11. Allocate the timers (design) ★★★★

On an STM32F446 design a system that must: drive two servos; dim one LED without flicker; run a control loop at exactly 1 kHz; measure an ultrasonic echo pulse (150 µs to 25 ms) to 1 µs; keep about twenty protocol timeouts of 10 ms to 5 s; and reset itself if the control loop stops. State which timer or mechanism serves each need, with clock settings, key register values, interrupts and their relative priorities. Say what you must check in the datasheet before drawing the schematic.

## 12. Jitter and lost ticks ★★★★

A 20 kHz timer interrupt runs a 5 µs handler on a Cortex-M4 at 16 MHz (12-cycle entry, ignore wait states). A UART handler of the same priority takes 8 µs. The main loop has a critical section (interrupts masked) of 40 µs. The UART interrupt has a lower IRQ number than the timer.

1. What is the worst-case delay from update event to the first instruction of the timer handler?
2. Can an update be lost? Show the timeline.
3. The timer also drives a PWM output. Which of its edges are affected?
4. Propose changes, in order of preference.
