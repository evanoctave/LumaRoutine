---
id: tb-4-06-timers-and-pwm
title: Timers and PWM
type: chapter
domain: embedded
tags: [timers, pwm, input-capture, systick, stm32, software-timers]
difficulty: 3
status: draft
prerequisites: [tb-4-04-gpio, tb-4-05-interrupts-and-exceptions]
next: [tb-4-07-adc-and-dac]
verified: "Host examples built and tested with gcc 13 and clang 18 (-std=c11 -Werror), also with ASan/UBSan, on Linux x86-64; TIM2/SysTick demo built with arm-none-eabi-gcc 13.2 and run under QEMU 8.2.2 (-M netduinoplus2, -icount shift=3); PWM, capture and preload behaviour shown only by a host model or described from documentation; not run on physical hardware; not built on macOS."
updated: 2026-12-22
---

# 4.06 — Timers and PWM

> **Why this matters**
> Almost everything firmware does has a time attribute: sample every millisecond, give up after 100 ms, drive a servo with a 1.5 ms pulse, measure how long an echo took. A hardware timer does these jobs with the accuracy of the clock and without the CPU, while code that counts loop iterations does them with the accuracy of nothing. Timers are also where clock trees, register semantics, interrupts and integer arithmetic meet, which is why interviewers like them.

## Learning objectives

After this chapter you can:

- compute PSC, ARR and CCR values for a required update rate, PWM frequency, duty cycle or pulse width, and state the resulting error and resolution;
- derive an STM32F446 timer's input clock from the bus clock and prescaler settings;
- predict what a preload (shadow) register does, and explain the glitch that appears without it;
- configure an update interrupt, PWM output and input capture from register names and bits;
- measure intervals longer than one counter period, including the pending-overflow race;
- write timeouts and software timers that survive tick-counter wraparound;
- quantify oscillator error, interrupt latency and jitter, and choose between SysTick, a general-purpose timer, the RTC and a watchdog.

## Prerequisites and where this leads

You need [GPIO](../04-gpio/README.md) (pin modes and alternate functions), [interrupts and exceptions](../05-interrupts-and-exceptions/README.md) (vector table, NVIC, priorities), [memory-mapped I/O](../03-memory-mapped-io-and-registers/README.md) (`volatile`, read-modify-write) and the integer conversion rules from [undefined behaviour and the integer rules](../../01-c-programming/07-undefined-behavior-and-integer-rules/README.md).

This leads to [ADC and DAC](../07-adc-and-dac/README.md), where timers trigger conversions; [DMA](../08-dma/README.md), where timer events move data; [watchdogs and fault handling](../09-watchdogs-and-fault-handling/README.md); [RTOS fundamentals](../17-rtos-fundamentals-and-freertos/README.md), whose scheduler is driven by a timer; and [motors, actuators and drivers](../../07-robotics-control/02-motors-actuators-and-drivers/README.md), where PWM moves something heavy.

## 1. A timer is a counter with a clock

A digital circuit has no notion of seconds. It has clock edges. A **hardware timer** is a binary counter that advances on edges of a known clock, plus comparators that act when the count reaches programmed values. If you know the clock frequency, a count is a duration.

This has a consequence worth stating first: the counter runs in parallel with the CPU. Once configured, it keeps exact count whether the processor is busy, stalled on flash, inside a higher-priority interrupt or asleep (in sleep modes that keep the peripheral clock). Software decides what the timer should do; hardware decides when.

The STM32 **time base** has three registers:

| Register | Role |
|---|---|
| `TIMx->PSC` | Prescaler. The counter clock is the timer input clock divided by `PSC + 1`. 16 bits on every timer. |
| `TIMx->CNT` | The counter itself. |
| `TIMx->ARR` | Auto-reload value. Counting up, the counter goes 0, 1, …, `ARR`, 0, … |

```mermaid
flowchart LR
    CK["timer input clock f_tim"] --> PSC["prescaler<br/>divide by PSC+1"]
    PSC -->|"f_cnt"| CNT["counter CNT"]
    ARR["ARR (preload + shadow)"] --> CMPA{"CNT reached ARR?"}
    CNT --> CMPA
    CMPA -->|yes| UEV["update event<br/>reload, set UIF, IRQ/DMA/trigger"]
    UEV --> CNT
    CCR["CCR1..4 (preload + shadow)"] --> CMPC{"compare"}
    CNT --> CMPC
    CMPC --> OUT["output mode logic"] --> PIN["pin TIMx_CHn"]
    PIN2["pin edge"] --> CAP["capture: CCR = CNT"]
    CNT --> CAP
```

The moment the counter wraps is the **update event** (UEV). It sets the update flag, can raise an interrupt or a DMA request, and loads buffered register values (section 4).

### The arithmetic

The counter clock and the update frequency are

$$f_{cnt} = \frac{f_{tim}}{PSC+1}, \qquad f_{update} = \frac{f_{tim}}{(PSC+1)(ARR+1)}$$

Both "+1" terms come from counting from zero. `PSC = 0` divides by 1. `ARR = 9` gives the ten counts 0 to 9. (`ARR = 0` blocks the counter.)

**Worked calculation 1: 1 kHz from 16 MHz.** The product $(PSC+1)(ARR+1)$ must be $16\,000\,000 / 1000 = 16\,000$. One choice is `PSC = 15`, `ARR = 999`: the counter ticks every 1 µs and wraps every 1000 µs. Another is `PSC = 0`, `ARR = 15999`: same rate, 62.5 ns per count. The second has 16 times finer resolution; the first has a counter whose value reads directly in microseconds. Choose on purpose.

**Worked calculation 2: 1 Hz from 90 MHz on a 16-bit timer.** The product is $9 \times 10^7$. A 16-bit `ARR` allows at most 65 536 counts, so $PSC+1 \ge \lceil 9\times10^7 / 65536 \rceil = 1374$. The convenient exact choice is `PSC = 8999` (10 kHz counter) and `ARR = 9999`.

**Worked calculation 3: longest period.** A 16-bit timer with both fields at maximum divides by $65536^2 = 2^{32}$: at 16 MHz that is 268 s. TIM2 and TIM5 on the F446 have 32-bit counters and reach $2^{48}$ counts.

Because $f_{tim}/f_{update}$ is often not an integer, or not factorable into the two fields, some targets are only approximated. Express the error in parts per million, $(f_{actual}-f_{target})/f_{target} \times 10^6$, and compare it with your clock's own tolerance (section 10). Rounding 7000 Hz from 90 MHz gives 12 857 counts and +11 ppm, smaller than a typical crystal's error.

A search for register values is a few lines. This one takes the smallest prescaler whose `ARR` fits, which maximises resolution:

```c
/* examples/timebase.c (excerpt) */
for (uint32_t psc = 0u; psc <= 0xFFFFu; psc++) {
    /* 64-bit: (psc+1) * target_hz overflows 32 bits long before the loop ends. */
    uint64_t div = (uint64_t)(psc + 1u) * target_hz;
    uint64_t counts = (timer_clk_hz + div / 2u) / div;    /* rounded arr+1 */
    if (counts < 2u) {
        return false;    /* target too fast: ARR = 0 stops the counter */
    }
    if (counts - 1u <= arr_max) {
```

"First fit" is not "best fit". For 1 Hz from 16 MHz on 16 bits it returns `PSC = 244` with 1.88 ppm error, although `PSC = 249`, `ARR = 63999` is exact. Writing a calculator that gets this right is part of the lab.

## 2. Where the timer clock comes from

Every calculation starts from $f_{tim}$, and getting it wrong is the most common timer bug: the code works, at half or double the intended rate.

On the STM32F446 the system clock (SYSCLK) is divided into HCLK for the core and AHB bus, and HCLK is divided again into two peripheral bus clocks, PCLK1 (APB1) and PCLK2 (APB2). Timers on APB1 are TIM2–TIM7 and TIM12–TIM14. Timers on APB2 are TIM1, TIM8 and TIM9–TIM11.

A timer's input clock is **not simply its PCLK**. With the reset setting of the `TIMPRE` bit (bit 24 of `RCC->DCKCFGR`, value 0):

- if that bus's APB prescaler is **1**, the timer clock equals PCLK;
- if the APB prescaler is **anything else** (2, 4, 8, 16), the timer clock is **2 × PCLK**.

With `TIMPRE = 1`:

- if the APB prescaler is 1, 2 or 4, the timer clock equals **HCLK**;
- otherwise it is **4 × PCLK**.

The rule is evaluated separately for APB1 and APB2, from `PPRE1` and `PPRE2` in `RCC->CFGR`.

| Configuration | PCLK1 | APB1 timer clock | PCLK2 | APB2 timer clock |
|---|---|---|---|---|
| Reset: 16 MHz HSI, all prescalers 1 | 16 MHz | 16 MHz | 16 MHz | 16 MHz |
| HCLK 180 MHz, APB1 /4, APB2 /2, TIMPRE 0 | 45 MHz | **90 MHz** | 90 MHz | **180 MHz** |
| Same, TIMPRE 1 | 45 MHz | 180 MHz | 90 MHz | 180 MHz |

The trap is that the first project usually runs at reset clocks, where PCLK and timer clock coincide. Weeks later someone enables the PLL, sets APB1 to /4 as the bus limit requires, and every timer on APB1 runs twice as fast as the `PCLK1 / (PSC+1)` in the code predicts. Compute the timer clock in one function, from the actual clock configuration, and use it everywhere.

Before any of this, the peripheral needs its clock enabled (`RCC->APB1ENR`, bit `TIM2EN` for TIM2). Registers of an unclocked peripheral ignore writes.

## 3. The general-purpose timer block

The F446 has several timer families:

| Timers | Family | Counter | Channels | Notes |
|---|---|---|---|---|
| TIM2, TIM5 | general purpose | 32-bit | 4 | long intervals, fine timestamps |
| TIM3, TIM4 | general purpose | 16-bit | 4 | |
| TIM9–TIM14 | small general purpose | 16-bit | 1 or 2 | |
| TIM6, TIM7 | basic | 16-bit | 0 | time base and DAC trigger only |
| TIM1, TIM8 | advanced control | 16-bit | 4 | complementary outputs, dead time, break input |

All share one register layout (`TIM_TypeDef` in the CMSIS header); simpler timers leave fields reserved. The registers you need first:

| Register (offset) | Bits used in this chapter |
|---|---|
| `CR1` (0x00) | `CEN` (0) enable, `UDIS` (1) suppress update events, `URS` (2) update request source, `OPM` (3) one pulse, `DIR` (4) direction, `CMS` (6:5) center-aligned mode, `ARPE` (7) ARR preload |
| `DIER` (0x0C) | `UIE` (0) update interrupt enable, `CC1IE` (1), `CC2IE` (2) |
| `SR` (0x10) | `UIF` (0), `CC1IF` (1), `CC2IF` (2), `CC1OF` (9) overcapture |
| `EGR` (0x14) | `UG` (0) software-generated update |
| `CCMR1` (0x18) | output: `OC1PE` (3), `OC1M` (6:4); input: `CC1S` (1:0), `IC1PSC` (3:2), `IC1F` (7:4) |
| `CCER` (0x20) | `CC1E` (0), `CC1P` (1), `CC1NE` (2), `CC1NP` (3) |
| `CCR1` (0x34) | compare or capture value |

In C these are the CMSIS masks: `TIM2->CR1 |= TIM_CR1_CEN;`, `TIM2->DIER |= TIM_DIER_UIE;`, `if (TIM2->SR & TIM_SR_UIF)`.

### Counter modes

With `CMS = 00`, `DIR` selects **up-counting** (0 → `ARR`, update on overflow) or **down-counting** (`ARR` → 0, update on underflow). With `CMS` non-zero the counter is **center-aligned**: it counts 0 → `ARR`−1, then `ARR` → 1, and repeats, with an update event at each turn. One full cycle takes $2 \cdot ARR$ counts, not $2(ARR+1)$. The three center-aligned settings differ in when compare flags are set. Change `CMS` only while the counter is stopped.

## 4. Preload registers: why updates are synchronised

`PSC`, `ARR` and `CCRx` can each be **buffered**. The address you write is a *preload* register; the comparator uses a hidden *shadow* (active) register; the hardware copies preload into shadow at the update event. `PSC` is always buffered. `ARR` is buffered when `CR1.ARPE = 1`. `CCR1` is buffered when `CCMR1.OC1PE = 1`.

Why? Software writes at arbitrary moments relative to the count. Consider an unbuffered `ARR` lowered from 999 to 499 while `CNT` is 700. Up-counting reload happens when `CNT` matches `ARR`, and 700 has already passed 499. The counter runs on to its maximum, wraps to 0 and only then finds 499. One period of 0.5 ms (at a 1 MHz count) becomes about 65 ms. With preload, the old period completes and the new one starts cleanly.

The same applies to duty cycle. Raise an unbuffered `CCR` after the output has already fallen, while `CNT` is still below the new value, and the output rises again: two pulses in one period. The host model in `examples/timer_model.c` shows both (output in the worked example). On an H-bridge, such a runt pulse is current you did not ask for.

```mermaid
sequenceDiagram
    participant SW as Software
    participant PL as Preload register
    participant SH as Shadow register
    participant CNT as Counter
    SW->>PL: write new ARR or CCR
    Note over SH,CNT: current period continues with the old value
    CNT->>CNT: reaches ARR
    PL->>SH: update event copies preload to shadow
    Note over SH,CNT: next period uses the new value, as a whole
```

Two consequences follow.

**Initialisation needs a forced update.** After reset the shadow of `PSC` is 0. Write `PSC = 15999` and enable the counter, and the first period runs undivided. Writing `EGR = TIM_EGR_UG` forces an update event that loads all shadows and clears the counter. On hardware that forced event also sets `UIF` (unless `CR1.URS = 1`, which restricts the flag and interrupt to counter overflow and underflow). Clear `UIF` before enabling the interrupt, or the first interrupt arrives immediately.

**Several registers can change together.** Set `CR1.UDIS = 1`, write `ARR`, `CCR1`, `CCR2`, then clear `UDIS`: no update event can fall between your writes and load a half-changed set.

## 5. The update interrupt and the SR flags

The bring-up order for a periodic interrupt:

```c
/* examples/qemu/main.c (excerpt) */
RCC_APB1ENR |= RCC_APB1ENR_TIM2EN;
(void)RCC_APB1ENR;                             /* let the clock enable take effect */
TIM2->CR1  = 0u;
TIM2->PSC  = psc;                              /* buffered until an update event   */
TIM2->ARR  = arr;
TIM2->EGR  = TIM_EGR_UG;                       /* force one, so PSC is loaded now  */
TIM2->SR   = ~TIM_SR_UIF;                      /* UG set UIF; discard it           */
TIM2->DIER = TIM_DIER_UIE;
NVIC_ISER0 = 1u << TIM2_IRQN;
TIM2->CR1  = TIM_CR1_ARPE | TIM_CR1_CEN;
```

Two enables are needed: `DIER.UIE` lets the timer assert its request, and the NVIC (IRQ 28 for TIM2) lets the core take it.

**Flags are cleared by writing zero.** The bits of `SR` are `rc_w0`: software can read them, writing 0 clears them, writing 1 does nothing. Therefore clear one flag with

```c
TIMx->SR = ~TIM_SR_UIF;        /* right: zero only in the UIF position */
TIMx->SR &= ~TIM_SR_UIF;       /* wrong: read-modify-write */
```

The second form reads `SR`, modifies the copy and writes it back. If `CC1IF` becomes set by hardware between the read and the write, the stale copy holds 0 in that position, and the write clears a flag nobody has seen. The first form writes 1 to every other bit, which is a no-op.

**The handler must clear the flag.** The request stays asserted while `UIF` and `UIE` are both set, so a handler that returns without clearing is re-entered at once and the main loop never runs again. Clear it **early** in the handler. A peripheral write travels through bus bridges, and a clear issued as the very last instruction can still be in flight when the exception returns, causing a spurious second entry; clearing first (or reading the register back) avoids this.

If an interrupt is delayed by more than one period, the flag is already set when the next update occurs and the two merge: **one interrupt, one lost tick**. A flag is not a counter.

## 6. Output compare and PWM

Each channel compares `CNT` with its `CCR`. In the plain **output compare** modes a match sets, clears or toggles the pin, giving edges at exact times with no software in the path. The **PWM modes** define the level over the whole period:

| `OC1M` | Name | Up-counting output |
|---|---|---|
| `110` | PWM mode 1 | active while `CNT < CCR`, inactive otherwise |
| `111` | PWM mode 2 | inactive while `CNT < CCR`, active otherwise |

"Active" is logical. `CCER.CC1P` selects whether active means high (0) or low (1). Mode 2 and inverted polarity look similar but align the pulse differently relative to other channels and to complementary outputs, so both exist.

```text
ARR = 9, CCR = 3, up-counting

CNT     0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9
        ______                  ______
mode 1 |      |________________|      |________________|
               ______________          ______________
mode 2 _______|              |________|              |_
        ^                       ^
        update event            update event
```

The **duty cycle** in mode 1 is

$$D = \frac{CCR}{ARR+1}$$

`CCR = 0` gives 0 %, and any `CCR > ARR` gives 100 %. (On a 16-bit timer with `ARR = 0xFFFF` you cannot write `ARR + 1`, so 100 % is unreachable: keep `ARR ≤ 0xFFFE`.)

To configure channel 1 as PWM: put the pin in alternate-function mode with the right AF number (from the datasheet's alternate function table), set `OC1M` and `OC1PE` in `CCMR1`, set `CC1E` in `CCER`, set `ARPE`, force an update, then `CEN`. `examples/qemu/pwm_servo.c` does this for TIM3 channel 1 on PA6 (AF2). Advanced timers additionally require `BDTR.MOE = 1`, without which the pins stay silent.

### Frequency against resolution

The number of distinct duty values equals the number of counts in a period, so for a fixed timer clock

$$N_{steps} = \frac{f_{tim}}{(PSC+1)\, f_{pwm}}, \qquad \text{bits} = \log_2 N_{steps}$$

With $f_{tim} = 90$ MHz and `PSC = 0`: at 1 kHz there are 90 000 steps (more than a 16-bit timer holds, so you must prescale); at 20 kHz, 4500 steps (12.1 bits); at 1 MHz, 90 steps (6.5 bits). Doubling the frequency costs one bit. This is arithmetic, not a peripheral limitation, and no register setting escapes it. (Dithering `CCR` across successive periods, often with DMA, buys average resolution at the price of low-frequency ripple.)

### Edge- and center-aligned

Edge-aligned PWM changes all outputs at the same instant, the start of the period. In center-aligned mode each pulse is symmetric about the counter's turning point:

```text
ARR = 5, CCR = 2, center-aligned PWM mode 1

CNT   0 1 2 3 4 5 4 3 2 1 0 1 2 3 4 5 4 3 2 1
      ___             ___ ___             ___
         |___________|       |___________|
```

Here $D = CCR/ARR$ and $f_{pwm} = f_{cnt}/(2\,ARR)$: for the same switching frequency and clock you get half as many steps. In exchange, different channels' edges no longer coincide (less supply noise), the harmonic content is better for motor phases, and the middle of the pulse is a known quiet instant at which to sample current. It is the usual choice for three-phase motor control.

### Application: LED dimming

Set a frequency above visible flicker (a few hundred hertz or more) and vary `CCR`. Perceived brightness is not proportional to duty: the eye resolves dim levels much better than bright ones, so a linear ramp appears to jump at the bottom and saturate at the top. Map the requested level through a gamma curve (an exponent near 2.2 is a common choice) using a table, and note that this is where resolution matters: the lowest steps of an 8-bit PWM are visibly discrete.

### Application: servo pulse

A hobby servo reads a **pulse width**, nominally 1 to 2 ms, repeated at about 50 Hz. Duty cycle as such is irrelevant; the absolute width commands the angle. With a 1 µs count (`PSC = 15` at 16 MHz) and `ARR = 19999`, `CCR` *is* the pulse width in microseconds: 1000 to 2000, centre 1500. That gives 1000 steps of travel. Real servos' end points vary, so treat the range as a limit to calibrate, never exceed it blindly (a servo driven into its mechanical stop draws stall current), and power it from its own supply with a common ground, not from the MCU board's 3.3 V.

### Application: motor drive

A motor's inductance averages the switched voltage into a nearly steady current, so duty controls average voltage. A GPIO pin cannot supply a motor; it drives a transistor stage (MOSFETs, a gate driver, a flyback path). Frequencies around 20 kHz and above keep the switching out of the audible range, at the cost of switching losses and resolution. The electrical side is in [motors, actuators and drivers](../../07-robotics-control/02-motors-actuators-and-drivers/README.md).

### Application: DAC by filtering

The average of a PWM signal is $D \cdot V_{DD}$. An RC low-pass filter with a cutoff far below $f_{pwm}$ keeps the average and attenuates the switching. For $1/(RC) \ll f_{pwm}$ the peak-to-peak ripple is approximately

$$\Delta V \approx \frac{V_{DD}\, D(1-D)}{f_{pwm}\, R C}$$

worst at $D = 0.5$. With 3.3 V, 20 kHz, R = 10 kΩ, C = 1 µF: $\Delta V \approx 3.3 \times 0.25 / (20000 \times 0.01) = 4.1$ mV, under half an 8-bit step (6.4 mV). The price is speed: settling to within half an 8-bit step of a full-scale change takes $RC \ln 512 \approx 62$ ms. A larger RC trades bandwidth for ripple. The output impedance is R, so buffer it before driving a load.

## 7. Input capture: measuring time

Input capture is output compare reversed. When a selected edge arrives on the channel's pin, hardware copies `CNT` into `CCR` and sets `CCxIF`. The timestamp is taken at the edge (plus a fixed synchroniser delay), however long the software takes to read it.

Configuration for channel 1: `CCMR1.CC1S = 01` (input 1 taken from the channel's own pin), optional digital filter `IC1F` (require several consistent samples, rejecting glitches) and event prescaler `IC1PSC` (capture every 1st, 2nd, 4th or 8th edge), `CCER.CC1P/CC1NP` for rising (00), falling (`CC1P`) or both (both set), then `CC1E` and `CC1IE`. Reading `CCR1` clears `CC1IF`. If a new edge arrives while the flag is still set, `CC1OF` reports that a value was overwritten.

**Period and frequency.** Capture consecutive rising edges; period $= (c_1 - c_0)/f_{cnt}$. With free-running `ARR = 0xFFFF`, computing `(uint16_t)(c1 - c0)` is correct across one wrap, provided the interval is shorter than one full counter period.

**Pulse width.** Capture a rising edge, switch polarity, capture the falling edge; or capture both edges and read the pin to know which. For short pulses use **PWM input mode**: two channels watch the same pin with opposite polarity, and the slave-mode controller resets the counter on the rising edge (`SMCR.TS = 101`, `SMS = 100`), so `CCR1` holds the period and `CCR2` the high time with no software arithmetic.

**Resolution against range.** One count is $1/f_{cnt}$. For a high-frequency signal the ±1 count uncertainty dominates: measuring 100 kHz with a 1 MHz counter gives a period of about 10 counts, 10 % quantisation. Count edges over a fixed gate time instead (clock the counter from the pin), or average over many periods.

### Overflow between captures

A 16-bit counter at 1 MHz wraps every 65.5 ms; a slow tachometer easily exceeds that. Count update events in the interrupt and combine them with the captured value. One race must be handled: the capture and the overflow can both be pending when the handler runs, and the hardware does not tell you which happened first.

```text
CNT   ... 65534 65535 | 0 1 2 ...          | = update (overflow)
case A      ^capture                       captured 65534: before the wrap
case B                    ^capture         captured 1: after the wrap
```

The captured value decides:

```c
/* examples/capture.h (excerpt) */
if (uif_pending && ccr < 0x8000u) {
    overflows++;
}
return ((uint64_t)overflows << 16) | ccr;
```

This is valid if the handler runs within half a counter period of the events. The same function, with `CNT` in place of `ccr`, extends a free-running counter into a wide timestamp. It assumes capture and update are read in one handler (TIM2–TIM5 share one vector for all their events).

## 8. Other modes in brief

**One-pulse mode** (`CR1.OPM = 1`): the counter stops at the next update event. Combined with PWM mode 2 and a trigger input, it emits one pulse after a delay of `CCR` counts with width `ARR − CCR + 1`, entirely in hardware.

**Encoder interface** (`SMCR.SMS = 001, 010` or `011`): the two channels of a quadrature encoder clock the counter, which counts up or down according to the phase order. `CNT` becomes a position; no interrupts per edge. Read it periodically and take a signed 16-bit difference to get velocity.

**Complementary outputs and dead time** (TIM1, TIM8): each of channels 1–3 has an inverted partner `CHxN` to drive the low-side switch of a half bridge. Real transistors turn off more slowly than instantly, so switching both at the same moment briefly shorts the supply (**shoot-through**). `BDTR.DTG` inserts a **dead time** during which both are off:

```text
          ____________              ____
OCxREF __|            |____________|
             _________                 _
CHx    _____|         |_______________|
        __                  _________
CHxN     |_________________|         |__
        |--|          |----|
        dead time     dead time
```

`DTG` is a piecewise encoding, not a plain count: for values up to 127, dead time is `DTG` × $t_{DTS}$ (a clock set by `CR1.CKD`); larger values use coarser steps, given in the reference manual's `BDTR` description. The required duration comes from the transistor and gate-driver datasheets. The **break input** disables the outputs in hardware on a fault, independent of software.

## 9. SysTick, general-purpose timers, RTC and watchdogs

| | SysTick | TIMx | RTC | IWDG / WWDG |
|---|---|---|---|---|
| Where | inside the Cortex-M core | STM32 peripheral | STM32 backup domain | STM32 peripheral |
| Counter | 24-bit down | 16/32-bit | calendar (h:m:s, date) | down counter |
| Clock | processor clock or external reference (HCLK/8 on STM32) | APB timer clock or pins | LSE crystal, LSI or divided HSE | IWDG: LSI; WWDG: PCLK1 |
| Pins | none | capture/compare | alarm/timestamp outputs and inputs | none |
| Purpose | OS or time-base tick | everything in this chapter | wall-clock time, wake-up from deep sleep | reset a system that stopped behaving |

**SysTick** has three working registers: `LOAD` (period minus one), `VAL` (any write clears it) and `CTRL` (`ENABLE`, `TICKINT`, `CLKSOURCE`, `COUNTFLAG`). Every Cortex-M has it, so RTOSes and HALs use it for the tick. A 24-bit reload limits a period to about 93 ms at 180 MHz.

**RTC** keeps time of day. It typically runs from a 32.768 kHz crystal ($2^{15}$ Hz, so a 15-stage divider yields 1 Hz), continues on the backup battery pin and survives most resets.

A **watchdog** is a timer whose expiry is a failure: software must reload it before it reaches the end, or the chip resets. The window watchdog also rejects a reload that comes too early. See [watchdogs and fault handling](../09-watchdogs-and-fault-handling/README.md).

For **measuring code**, the Cortex-M4 offers `DWT->CYCCNT`, a 32-bit core cycle counter, enabled through `CoreDebug->DEMCR` (`TRCENA`) and `DWT->CTRL` (`CYCCNTENA`). This chapter did not check whether QEMU implements it.

## 10. Software time

One hardware timer can serve any number of software deadlines. The usual structure is a **tick counter** incremented by a periodic interrupt:

```c
static volatile uint32_t g_ms;
void SysTick_Handler(void) { g_ms++; }
```

At 1 kHz a 32-bit counter wraps after $2^{32}$ ms = 49.7 days. Firmware runs longer than that. The code must be correct across the wrap, and the test must not take seven weeks.

### Wraparound-safe arithmetic

Unsigned arithmetic in C is modulo $2^{32}$. Therefore `(uint32_t)(now - start)` is the true elapsed count whenever the true interval is below $2^{32}$, whether or not the counter wrapped in between. Example: `start = 0xFFFFFFF0`, `now = 0x00000054`: the difference is `0x64` = 100.

```c
if (now - start >= timeout) { ... }     /* right */
if (now >= start + timeout) { ... }     /* wrong */
```

In the wrong form, `start + timeout` wraps to a small number while `now` is still large, so the timeout fires at once. It works for 49 days and then fails.

When you store an absolute **deadline**, you cannot distinguish "far in the future" from "far in the past" across the whole range, so split it in half: the deadline has been reached if `(uint32_t)(now - deadline) < 0x80000000u`. This is valid for deadlines less than $2^{31}$ ticks away. (Casting the difference to `int32_t` and testing `>= 0` is common; that conversion is implementation-defined for large values, while the unsigned comparison is fully portable.) `examples/swtime.h` packages both forms, taking `now` as a parameter so that a test can start the clock just below the wrap.

A 64-bit millisecond counter never wraps in practice, but a 32-bit core reads it in two loads, and the interrupt can fall between them. Read it inside a critical section, or read high, low, high and retry if the high words differ.

### Software timers

A **software timer** is a deadline plus a callback. Three data structures dominate:

- **An array scanned every tick.** O(n) per tick, trivial, and the right answer for a handful of timers.
- **A sorted list**, often as a **delta list**: each node stores ticks after its predecessor, so a tick touches only the head. Insertion is O(n).
- **A timer wheel**: an array of N slots; a timer due in d ticks goes into slot `(now + d) % N` with a count of `d / N` remaining revolutions. Insert and cancel are O(1); each tick processes one slot. Hierarchical wheels add coarser levels for long delays. This is the structure of choice when a network stack holds thousands of timeouts that are usually cancelled before expiring (Varghese and Lauck, "Hashed and Hierarchical Timing Wheels", SOSP 1987).

`examples/swtimer.c` implements the delta list:

```c
/* examples/swtimer.c (excerpt) */
while (l->head != NULL && l->head->delta <= ticks) {
    swtimer_t *t = l->head;
    ticks -= t->delta;           /* list time is now exactly t's expiry instant */
    l->head = t->next;
    t->armed = false;
    if (t->period != 0u) {
        insert(l, t, t->period); /* relative to the expiry, not to "now": no drift */
    }
    t->fn(t->arg);               /* may start or stop any timer, including t */
}
```

Design points that matter in any such module: callbacks run in the context that calls `advance` (the main loop, so they may take their time and need no locking, but must not block); a periodic timer is rescheduled from its **scheduled** expiry, not from when it was serviced; and the list is consistent before the callback runs, so the callback may restart or cancel timers.

**Drift against jitter.** Jitter is variation of individual firing times around the ideal grid. Drift is the accumulation of error. Writing `next = now + period` turns every late service into permanent drift; `next += period` keeps the grid, so a late firing is followed by a shorter gap. Decide also what happens after a long stall: run the callback once per missed period (catch-up burst), or once with a missed count.

### Polling or interrupts, and why not delay loops

**Polling** a timer (`while (now - start < 5) {}` or checking `UIF`) is simple and has little overhead, but nothing else happens meanwhile, and the response time is the loop's duration. **Interrupts** give bounded response and allow sleeping (`WFI`), at the cost of concurrency: shared data needs `volatile` and sometimes critical sections. A common good design is a short ISR that records time or sets a flag, and a main loop that does the work, using non-blocking timeouts. For the most time-critical signals use neither: let output compare, capture or DMA do it in hardware.

A **delay loop** (`for (volatile int i = 0; i < 100000; i++) {}`) has a duration that depends on compiler, optimisation level, clock frequency, flash wait states and cache, and every interrupt lengthens it. Without `volatile`, the compiler may delete it entirely, since it has no observable effect. It also cannot be used as a timeout on a hardware flag with any known bound. For short delays, busy-wait on a free-running timer: `while ((uint16_t)(TIM6->CNT - start) < us) {}`.

## 11. Accuracy: oscillators, latency and jitter

### Oscillator tolerance

A timer counts its clock perfectly. The clock is the error. Tolerance is quoted in **parts per million**: 1 ppm of a day is 86.4 ms.

| Source | Typical magnitude | Error per day |
|---|---|---|
| Watch or MCU crystal, 20 ppm | 0.002 % | 1.7 s |
| Internal RC at 1 % | 10 000 ppm | 14.4 min |

The F446's HSI is factory-trimmed to about ±1 % at room temperature and is allowed to deviate by several percent over the full temperature range; take the limits from the "HSI oscillator" table in DS10693. The LSI is far looser still. Crystals have a temperature dependence as well; 32 kHz tuning-fork crystals follow a parabola around room temperature. Consequences: UART works on HSI because it tolerates a few percent; a clock that must keep time, CAN at high rates and USB need a crystal; the RTC has a calibration register to cancel a measured crystal offset.

Note what cross-checking one timer against SysTick proves. Both derive from the same oscillator, so the comparison detects **configuration** errors (wrong prescaler, wrong assumed bus clock) and is blind to oscillator error. Measuring that needs an independent reference: an LSE crystal, a GPS pulse, a frequency counter or a calibrated logic analyzer.

### Latency and jitter of timer ISRs

**Latency** is the delay from the update event to the first useful instruction of the handler. A Cortex-M4 takes 12 cycles to enter an exception from zero-wait-state memory: 750 ns at 16 MHz. Add the handler's prologue, flash wait states, and above all the time during which the interrupt cannot be taken: a critical section with interrupts masked, or a handler of equal or higher priority already running.

**Jitter** is the variation of that latency. Multi-cycle instructions, wait states and tail-chaining (which is *shorter* than a fresh entry) contribute tens of cycles; long critical sections and higher-priority handlers contribute whatever they last, which is usually the dominant term. A pin toggled in the ISR carries all of it. A pin driven by output compare carries none: the edge is produced by the timer, and software has a whole period to write the next `CCR` into the preload register.

That is the general design rule: **let hardware place the edges and timestamp the edges; let software decide the numbers, with a deadline of one period.**

## Worked example

Goal: choose register values, check PWM and preload behaviour, and confirm a 10 Hz interrupt against an independent counter. Run from `examples/`.

### Step 1: the calculator

`make run` first prints:

```text
16-bit timer:
clk= 16000000 target=    50 Hz  PSC=    4 ARR=     63999 actual=     50.0000 Hz err=    +0.00 ppm steps=64000
clk= 16000000 target=     1 Hz  PSC=  244 ARR=     65305 actual=      1.0000 Hz err=    +1.88 ppm steps=65306
clk= 16000000 target=  1000 Hz  PSC=    0 ARR=     15999 actual=   1000.0000 Hz err=    +0.00 ppm steps=16000
clk= 90000000 target= 20000 Hz  PSC=    0 ARR=      4499 actual=  20000.0000 Hz err=    +0.00 ppm steps=4500
clk= 90000000 target=  7000 Hz  PSC=    0 ARR=     12856 actual=   7000.0778 Hz err=   +11.11 ppm steps=12857
clk= 16000000 target=12000000 Hz  unreachable
32-bit timer:
clk= 16000000 target=     1 Hz  PSC=    0 ARR=  15999999 actual=      1.0000 Hz err=    +0.00 ppm steps=16000000
```

For a 50 Hz servo the calculator offers 64 000 steps (0.3125 µs each). Choosing `PSC = 15`, `ARR = 19999` instead gives up resolution nobody needs so that `CCR` reads in microseconds.

### Step 2: waveforms from a host model

QEMU does not show timer pins, so the second program of `make run` uses a **model** of one channel, written from the reference manual's description. It is evidence about the model, not about silicon. `#` is active, `_` inactive, `|` an update event:

```text
mode 1 ARR=9 CCR=3      ###_______|###_______|###_______|
mode 2 ARR=9 CCR=3      ___#######|___#######|___#######|
center ARR=5 CCR=2      ##___|___##|##___|___##|##___|___##|

CCR changed 3 -> 7 while CNT=5:
  OCPE=0 (immediate)    ###__##___|#######___|#######___|
  OCPE=1 (preloaded)    ###_______|#######___|#######___|

ARR lowered 999 -> 499 while CNT=700, 16-bit counter:
  ARPE=0: next update after 65336 counts
  ARPE=1: next update after 300 counts
```

The `OCPE=0` line has two pulses in its first period. The `ARPE=0` case is one period 130 times too long.

### Step 3: TIM2 against SysTick under QEMU

The firmware assumes a timer clock, derives `PSC` and `ARR` for a 1 µs count and a 10 Hz update, and then checks the assumption twice with SysTick as the yardstick: how far `CNT` moves in 50 ms, and the spacing of update interrupts. `make qemu-test`:

```text
assumed timer clock 1000000000 Hz -> PSC=999 ARR=99999
CNT advanced 49994 counts in 50 ms (expected about 50000)
update 1: +100 ms
update 2: +100 ms
update 3: +100 ms
update 4: +100 ms
update 5: +101 ms
update 6: +100 ms
update 7: +100 ms
update 8: +100 ms
update 9: +100 ms
servo registers: PSC=15 ARR=19999 CCR1=1500 CCMR1=0x00000068 (waveform not observable in QEMU)
PASS: TIM2 and SysTick agree
```

Run to run, individual lines move by a millisecond. Now build with the real board's 16 MHz assumption and run that on QEMU (`make qemu-wrong-clock`, a target that expects failure):

```text
assumed timer clock 16000000 Hz -> PSC=15 ARR=99999
CNT advanced 24650 counts in 50 ms (expected about 50000)
update 1: +2 ms
update 2: +2 ms
update 3: +2 ms
update 4: +1 ms
...
FAIL: TIM2 and SysTick disagree
```

The arithmetic predicts $10^9/16 = 62.5$ MHz and an update every 1.6 ms, which the 1–2 ms readings show. (The `CNT` line is meaningless here: the interval exceeds the period many times, so the modular difference has lost whole periods.) A cross-check of a few lines turns a silently wrong rate into a failed test.

### What this QEMU run does and does not show

QEMU 8.2.2's STM32F2xx timer model differs from the silicon. The following was observed with small throwaway probe programs on this version:

- the timers count at 1 GHz, not at any modelled bus clock (RCC is not modelled);
- `CNT` runs freely: it does not wrap at `ARR` and does not stop when `CEN` is cleared;
- `EGR.UG` does not set `UIF`;
- the update period is right only if the timer is set up immediately after reset. Started 100 ms after reset with a 100 ms period, interrupts arrived 200 ms apart. This is why the demo configures TIM2 first;
- a handler that leaves `UIF` set is *not* re-entered, unlike on hardware;
- there are no observable pins, so no PWM or capture.

The demo also busy-waits instead of using `WFI`, because with `-icount` the measured intervals were irregular when the core slept. Treat QEMU as a check of code structure (vector, NVIC, register addresses), not of timing behaviour.

## Common mistakes

**1. Every timer period is wrong by a factor of 2 (or 4) after enabling the PLL.**
*Symptom:* LEDs blink twice as fast; servo jitters or slams. *Cause:* timer clock taken as PCLK while the APB prescaler is not 1. *Fix:* apply the rule of section 2 in one function. *Catch earlier:* toggle a pin at 1 kHz after every clock-tree change and measure it.

**2. Period off by one.**
*Symptom:* frequency low by 1/N, visible as slow drift against a reference. *Cause:* `ARR = N` or `PSC = N` where `N − 1` was meant. *Fix:* write the "− 1" where the value is computed. *Catch earlier:* a host test of the calculator with exact cases.

**3. First period after start-up is wrong, or an interrupt fires immediately.**
*Symptom:* one very short or very fast first tick. *Cause:* `PSC` not yet loaded into its shadow; or `EGR.UG` set `UIF`, which fired as soon as `UIE` was enabled. *Fix:* `UG`, then clear `UIF`, then enable. *Catch earlier:* log a timestamp for the first three interrupts.

**4. The main loop stops; the ISR runs continuously.**
*Symptom:* system appears hung as soon as the timer starts. *Cause:* the handler never clears `UIF`, or clears the wrong timer's flag. *Fix:* `TIMx->SR = ~TIM_SR_UIF;` at the top. *Catch earlier:* halt in the debugger and inspect `SR` and the active exception. QEMU will not reproduce this one.

**5. Capture events vanish now and then.**
*Symptom:* rare missing measurement. *Cause:* `TIMx->SR &= ~FLAG` clears a flag set between read and write. *Fix:* plain assignment of the complemented mask. *Catch earlier:* review rule: no compound assignment on `rc_w0` registers.

**6. A timeout fires instantly, or never, after weeks of uptime.**
*Symptom:* field failure around 49.7 days at a 1 kHz tick. *Cause:* comparing `now >= start + timeout`. *Fix:* `now - start >= timeout`. *Catch earlier:* test with the fake clock just below `0xFFFFFFFF`, or boot the firmware with the tick counter preset near the wrap.

**7. Duty-cycle changes cause a click, spike or stretched period.**
*Symptom:* occasional glitch while updating. *Cause:* `OC1PE` or `ARPE` clear. *Fix:* enable preload. *Catch earlier:* review the init code for both bits; look for runts with a logic analyzer's glitch trigger.

**8. PWM configured but the pin is flat.**
*Symptom:* registers look right, `CNT` runs, no signal. *Cause:* pin not in alternate-function mode or wrong AF number; `CC1E` clear; on TIM1/TIM8, `MOE` clear; GPIO or timer clock disabled. *Fix:* check in that order. *Catch earlier:* dump the registers and compare them field by field with the manual.

**9. A periodic task slowly falls behind.**
*Symptom:* a "1 s" job runs 1.00x s apart. *Cause:* rescheduling from the service time. *Fix:* `next += period`. *Catch earlier:* test the scheduler with a fake clock advanced in irregular steps.

## In industry

- **Motor control** (drones, e-bikes, industrial drives) uses advanced timers in center-aligned mode with dead time, the break input wired to an overcurrent comparator, and ADC sampling triggered by the timer at the middle of the pulse.
- **Switch-mode power supplies and LED drivers** are PWM loops; some STM32 families add a high-resolution timer (HRTIM) for sub-nanosecond edges (not on the F446).
- **Protocols with hard timing**, such as addressable LEDs and RC receiver signals (PPM, DShot), are commonly generated or decoded with timer capture/compare plus DMA instead of bit-banging.
- **RTOS kernels** build delays and timeouts on the tick. FreeRTOS software timers run in a dedicated service task (`timers.c`) and handle tick overflow explicitly; reading it after this chapter is worthwhile. Tickless idle stops the periodic tick and programs a timer for the next deadline to save power.
- **Linux** has a timer wheel for coarse timeouts (`kernel/time/timer.c`) and high-resolution timers kept in a red-black tree (`hrtimer.c`), the same split between cheap cancellable timeouts and precise expiry. Its `time_after()` macros are the signed-difference comparison of section 10.
- **Production test and bring-up** use a logic analyzer or oscilloscope on a toggled pin to measure period, jitter and ISR duration: see [test equipment](../../05-electronics-hardware/14-test-equipment-oscilloscopes-logic-analyzers/README.md).

## Reading the documentation

Four documents answer four different questions.

1. **RM0390, the STM32F446 reference manual** (how the peripheral behaves). Read "General-purpose timers (TIM2 to TIM5)" in this order: the introduction and block diagram; "Time-base unit" and "Counter modes" with their waveform figures (the figures show exactly on which edge preload takes effect); the mode you need ("PWM mode", "Input capture mode"); then only those registers. For clocks, read the clock section of the "Reset and clock control" chapter and the `TIMPRE` bit in `RCC_DCKCFGR`. Advanced, basic, RTC and watchdog peripherals have their own chapters.
2. **DS10693, the STM32F446 datasheet** (which pin, which limits). The alternate function table gives pin-to-timer-channel mapping and AF numbers; the electrical characteristics give oscillator accuracy and maximum timer clocks.
3. **PM0214, the Cortex-M4 programming manual** (core things): the "SysTick timer" section, and exception entry and priorities.
4. **The CMSIS header** `stm32f446xx.h` (exact spellings). Search for `TIM_CR1_` to list a register's bit masks; `IS_TIM_32B_COUNTER_INSTANCE` and its neighbours state which instances have which features.

Two application notes are worth knowing: **AN4013**, an overview of STM32 timers across families, and **AN4776**, a cookbook of general-purpose timer configurations. Before chasing a strange behaviour, read the device's **errata sheet**. When the manual's prose is ambiguous, its timing figure is usually not.

## Practical lab

Build two modules the way firmware should be built, on the host first: a clock-and-PWM planner that turns requirements into register values (bus clock rule, best-fit `PSC`/`ARR`, duty and pulse conversion), and a fixed-capacity software-timer pool driven by a fake clock, including the wraparound and missed-period cases. Tests fail on the skeleton. See [lab.md](lab.md).

## Exercises

See [exercises.md](exercises.md). Worked solutions are kept separately in `solutions/`; attempt each exercise first.

## Knowledge check

Take the quiz in [quiz.yaml](quiz.yaml): `eng quiz tb-4-06-timers-and-pwm`. Flashcards are in [flashcards.yaml](flashcards.yaml).

## Interview questions

Model answers are in [interview.yaml](interview.yaml).

1. You need a 1 kHz interrupt from a timer. Walk me through everything from the clock to the handler.
2. Why do timers have preload registers?
3. How do you implement a timeout that survives tick counter rollover?
4. What limits PWM resolution, and how would you choose a PWM frequency?
5. How would you measure the frequency and duty cycle of an incoming signal?
6. Why is `TIMx->SR &= ~TIM_SR_UIF` a bug?
7. A periodic control task has too much jitter. How do you find out why and fix it?
8. Design a software timer service for firmware with a few hundred timeouts.

## Summary

- A timer counts a divided clock: $f_{update} = f_{tim}/((PSC+1)(ARR+1))$.
- On the F446 with `TIMPRE = 0`, the timer clock is PCLK if the APB prescaler is 1 and 2 × PCLK otherwise.
- Preload registers make changes take effect on period boundaries. Force an update at init and clear the resulting flag.
- `SR` flags are cleared by writing 0; write the complemented mask, never read-modify-write.
- PWM duty is `CCR/(ARR+1)` (edge) or `CCR/ARR` (center); steps × frequency is fixed by the clock.
- Capture timestamps edges in hardware; extend it with an overflow count and resolve the pending-overflow race.
- Elapsed time is `now - start` in unsigned arithmetic. Periodic deadlines advance by the period.
- Accuracy comes from the oscillator; jitter from software. Put edges in hardware.

## References

- STMicroelectronics, RM0390, *STM32F446xx advanced Arm-based 32-bit MCUs* reference manual: timer, RCC, RTC and watchdog chapters. https://www.st.com
- STMicroelectronics, DS10693, STM32F446xC/E datasheet: alternate function mapping; electrical characteristics.
- STMicroelectronics, PM0214, *STM32 Cortex-M4 MCUs and MPUs programming manual*: SysTick timer; exceptions.
- STMicroelectronics, AN4013 (timer overview) and AN4776 (general-purpose timer cookbook).
- CMSIS device header `stm32f446xx.h` and core header `core_cm4.h` (vendored in `third_party/cmsis/`).
- J. Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed.: SysTick; exception handling.
- E. White, *Making Embedded Systems*, 2nd ed.: the chapter on timers.
- G. Varghese and T. Lauck, "Hashed and Hierarchical Timing Wheels: Data Structures for the Efficient Implementation of a Timer Facility", SOSP 1987.
- cppreference, "Implicit conversions" (integral conversions). https://en.cppreference.com
