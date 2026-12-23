---
id: kb-clock-trees-and-plls
title: Clock Trees and Phase-Locked Loops
type: note
domain: embedded
tags: [clock, pll, rcc]
difficulty: 3
status: draft
prerequisites: [kb-memory-mapped-io]
next: [kb-timers-and-counters]
verified: false
updated: 2026-12-23
aliases: [clock tree, PLL, RCC]
sources: [tb-4-01-microcontroller-architecture, tb-4-19-stm32-development]
---

# Clock Trees and Phase-Locked Loops

A clock tree is the network that takes one or more oscillators and derives the clocks for the core, buses and peripherals through multiplexers, a phase-locked loop (PLL) and prescalers. A PLL multiplies a reference frequency by locking a voltage-controlled oscillator (VCO) to it through a feedback divider. On STM32 the Reset and Clock Control (RCC) block configures all of this.

```
HSI 16 MHz (RC) --\
                   +--> /M --> x N (VCO) --> /P --> SYSCLK --> AHB prescaler --> HCLK
HSE (crystal/ext) -/                     \-> /Q --> 48 MHz domain        HCLK --> APB1, APB2
```

HSI is the high-speed internal RC oscillator; HSE is the high-speed external source. AHB and APB are the Advanced High-performance Bus and Advanced Peripheral Bus.

## Main PLL (STM32F446, reference manual RM0390)

$$f_{VCO\,in}=\frac{f_{src}}{M},\quad f_{VCO}=f_{VCO\,in}\cdot N,\quad f_{SYSCLK}=\frac{f_{VCO}}{P},\quad f_Q=\frac{f_{VCO}}{Q}$$

VCO input must be 1 to 2 MHz (2 MHz preferred to limit jitter), VCO output 100 to 432 MHz, $P \in \{2,4,6,8\}$. Maxima: SYSCLK 180 MHz (needs over-drive mode), APB1 45 MHz, APB2 90 MHz.

| From HSI, M=8 | N | P | Q | SYSCLK | Q output |
|---|---|---|---|---|---|
| USB-capable | 168 | 2 | 7 | 168 MHz | 48 MHz |
| Maximum speed | 180 | 2 | any valid | 180 MHz | main PLL cannot give 48 MHz |

## Order when speeding up

1. Enable the source and wait for its ready flag.
2. Set the voltage scaling (and over-drive if needed).
3. Raise flash wait states first (5 at 180 MHz with a 2.7 to 3.6 V supply) and set bus prescalers.
4. Configure and enable the PLL, wait for lock.
5. Switch SYSCLK and wait until the switch status confirms it.

When slowing down, lower the wait states **after** the clock.

## Pitfalls

- When an APB prescaler is not 1, the timers on that bus run at twice the APB clock (with the default `TIMPRE` setting). Timer periods come out wrong by a factor of 2.
- Baud rates and delays computed from a stale frequency after a clock change.
- Using the internal RC oscillator where the protocol needs crystal accuracy, such as CAN at high bit rates or USB.
- Assuming the board has a crystal. On the NUCLEO-F446RE the default HSE source is the 8 MHz clock from the on-board ST-LINK, which needs HSE bypass mode; check the board user manual.
- Waking from Stop mode on HSI and not restoring the PLL.

## Related

- [[crystal-oscillators]]
- [[low-power-modes]]
- [[baud-rate-and-timing-error]]
- [[can-bit-timing]]
- [[timers-and-counters]]
- [[pwm]]
