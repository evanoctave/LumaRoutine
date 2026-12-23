---
id: tb-4-06-timers-and-pwm-solutions
title: "Timers and PWM: solutions"
type: doc
domain: embedded
tags: [timers, pwm, solutions]
status: draft
updated: 2026-12-22
---

# Solutions: Timers and PWM

Source files for exercises 4, 7 and 10 are in this directory: `make test`.

## 1. Clock tree to registers

1. APB1 is divided by 4, so PCLK1 = 42 MHz and, the prescaler not being 1, TIM3 gets 84 MHz. APB2 is divided by 2: PCLK2 = 84 MHz, TIM1 gets 168 MHz.
2. `PSC = 83` (84 MHz / 84 = 1 MHz), `ARR = 9999` (10 000 µs).
3. With `TIMPRE = 1` and an APB prescaler of 4, the timer clock is HCLK = 168 MHz, double the previous value. The count is now 0.5 µs and the update rate 200 Hz.

## 2. Four channels, one counter

One period is 8 counts.

```text
CNT  01234567 01234567
CH1  ##______ ##______    25 %
CH2  __###### __######    75 %
CH3  ######## ########   100 %  (CCR = 8 > ARR)
CH4  ________ ________     0 %
```

Center-aligned: channel 1 has $D = CCR/ARR = 2/7 \approx 28.6$ %. The period becomes $2 \cdot ARR = 14$ counts instead of $ARR + 1 = 8$, so the frequency is 8/14 = 4/7 of the old one.

## 3. The flag that disappeared

`&=` is three steps.

1. The CPU reads `SR`: `UIF = 1`, `CC1IF = 0`.
2. An edge arrives: hardware copies `CNT` into `CCR1` and sets `CC1IF`.
3. The CPU writes back the modified copy, which has 0 in the `UIF` position (intended) and 0 in the `CC1IF` position (stale). Writing 0 clears, so the capture flag is erased.
4. The handler's capture test reads 0, or no further interrupt is taken. The edge is never processed.

Fix: `TIM3->SR = ~TIM_SR_UIF;`. Writing 1 to an `rc_w0` bit has no effect.

On `CR1`, a read-modify-write is the right operation: it is an ordinary read/write register whose other bits must be preserved, and writing a complemented mask would set them all. It is unsafe only if hardware or another context can change `CR1` in between: hardware clears `CEN` in one-pulse mode, so `CR1 |= ...` racing with the end of a pulse can restart the counter.

## 4. Predict the output

```text
1 0
0 0
1 1
0 1
```

`start + timeout` wraps to `0x100`.

- `now = 0xFFFFFF80` (128 ticks elapsed): the absolute comparison says expired because `0xFFFFFF80 >= 0x100`. Wrong. The difference is `0x80 < 0x200`: correct.
- `now = 0x50` (336 elapsed): both say not expired; the first only by accident.
- `now = 0x100` (512 elapsed): both say expired.
- `uint16_t` operands are promoted to `int` before subtraction, so `5 - 65530 = -65525`, not `>= 10`. Casting the result back to `uint16_t` gives 11. Elapsed-time arithmetic on a 16-bit counter needs that cast.

## 5. Bring-up review

| Defect | Symptom on its own | Fix |
|---|---|---|
| TIM2 clock never enabled | register writes are ignored; nothing happens | set `RCC_APB1ENR_TIM2EN` |
| NVIC not enabled | counter runs, `UIF` sets, handler never called | `NVIC_EnableIRQ(TIM2_IRQn)` |
| Handler does not clear `UIF` | handler re-entered forever; main never progresses | `TIM2->SR = ~TIM_SR_UIF;` first |
| `g_seconds` not `volatile` | with optimisation, the `while` loop may never see the change | declare `volatile` |
| `PSC = 16000`, `ARR = 1000` | period is 16001 × 1001 / 16 MHz = 1.00106 s, about 92 s slow per day | 15999 and 999 |
| `PSC` not loaded before start | first update after 1001 undivided clocks (about 63 µs), so the first "second" is nearly zero | `EGR = TIM_EGR_UG`, then clear `UIF` before enabling the interrupt |

Adding the `UG` without the `SR` clear introduces an immediate interrupt instead.

## 6. Frequency and resolution budget

1. Edge: `PSC = 0`, `ARR = 4499`: 4500 steps, 12.1 bits. Center: `PSC = 0`, `ARR = 2250`: $90\,\text{MHz}/(2 \cdot 2250) = 20$ kHz, duty values 0 to 2250, 11.1 bits. Both meet it.
2. Edge: 2048 non-zero levels are `CCR` = 1…2048 with `ARR = 2047`: 43.95 kHz. Center: `CCR` = 1…2048 with `ARR = 2048`: $90\,\text{MHz}/4096 = 21.97$ kHz.

## 7. Frequency meter

`ex07_meter.c`. The points to compare with your design:

- The capture function does not modify the overflow count when it sees a pending update; it uses a local incremented value. The overflow function, called afterwards, does the counting. One owner per variable prevents double counting.
- The half-range test on `ccr` orders the two events.
- "Signal lost" clears `have_last`, so the first edge after silence only establishes a reference.
- Subtracting full timestamps handles any number of wraps.

## 8. The slow scheduler

Each run happens up to 7 ms after it is due, and `last = now_ms` makes that late instant the base of the next interval. Lateness accumulates: the period is between 1000 and 1007 ms, so an hour holds at least $\lfloor 3\,600\,000/1007 \rfloor = 3574$ runs, up to 26 missing.

```c
uint32_t n = (now_ms - last) / 1000u;   /* whole periods elapsed */
if (n != 0u) {
    last += n * 1000u;                  /* stay on the grid */
    report();                           /* n - 1 were missed */
}
```

After a 10 s block this reports once and resumes on the original grid. `last += 1000` alone would emit ten reports back to back, which is right only if each period's work must be done.

## 9. Oscillator budget

1. A week is 604 800 s. At 1 %: 6048 s, about 101 minutes. At 20 ppm: 12.1 s.
2. $5/604800 = 8.3$ ppm. Options: a tighter crystal or a temperature-compensated oscillator; measure each unit's offset and correct it (in software or with the RTC calibration register), remembering temperature; synchronise more often.
3. That the two were configured consistently. They share one oscillator, so its error appears in both and cancels.

## 10. 64-bit microseconds

`ex10_micros64.c`. The naive version fails in two ways: the handler runs between reading `high` and `CNT` (old high, new low: 71.6 minutes in the past), and with interrupts blocked the wrap is pending but uncounted. The solution reads `high`, `CNT`, the pending flag, re-reads `CNT` if the flag is set so that the value is certainly after the wrap, and retries if `high` changed. Note one assumption: the handler must clear `UIF` and increment `high` without `micros64` being able to run in between; if a higher-priority interrupt can preempt the TIM2 handler between those two statements, it sees neither. Do both inside a short critical section.

## 11. Allocate the timers

One reasonable design. Clocks: HSE crystal and PLL to 168 MHz, APB1 /4 (timers 84 MHz), APB2 /2 (timers 168 MHz).

| Need | Resource | Settings | Interrupt |
|---|---|---|---|
| Two servos | TIM3 CH1, CH2 PWM mode 1, preload | `PSC=83`, `ARR=19999`, `CCR` 1000–2000 | none |
| LED | TIM4 CH1 PWM, 1 kHz, gamma table | `PSC=1`, `ARR=41999` | none |
| Control loop | TIM6 update | `PSC=83`, `ARR=999` | high |
| Echo | TIM2 input capture, both edges, 1 MHz free-running | `PSC=83`, `ARR` max | highest: the first capture must be read within 150 µs |
| Timeouts | SysTick 1 ms plus a software-timer array | about 20 entries need no wheel | lowest; callbacks in main loop |
| Recovery | IWDG, refreshed only when the control loop has run since the last refresh | timeout with wide margin for LSI tolerance | none |

Using two channels for capture (rising on one, falling on the other) removes the 150 µs deadline altogether. Check in the datasheet: that each channel is available on the chosen pin and AF number without colliding with the debugger or virtual COM port pins; whether the echo pin tolerates the sensor's output voltage; maximum bus and timer clocks. Outside the MCU datasheet: servo supply current and grounding.

## 12. Jitter and lost ticks

Entry is 12/16 MHz = 0.75 µs.

1. The update occurs just as the critical section begins. The UART request arrives during it. On unmasking, both are pending at equal priority; the lower IRQ number (UART) runs first: 40 + 0.75 + 8 µs, then tail-chaining (6 cycles, 0.375 µs) into the timer handler: about **49.1 µs**.

```text
t=0     update 1; masked
t=40    unmask -> UART handler (entry to 40.75, runs to 48.75)
t=49.1  timer handler starts, clears UIF
t=50    update 2 sets UIF again: pending
t=54.1  handler returns, re-entered for update 2
```

2. Under exactly these numbers no update is lost, with under 1 µs to spare. Had the handler not cleared `UIF` before t = 50, two updates would have merged. Flash wait states, the handler prologue or a slightly longer critical section would remove the margin.
3. No PWM edge moves: hardware makes them. What is late is the new `CCR` value: with preload it applies at the next update after the write, so the output repeats a stale value for a period.
4. In order: shorten the critical section, or mask only up to the UART's priority with `BASEPRI`; give the timer a higher priority than the UART; move UART data with DMA; shorten both handlers; raise the clock.
