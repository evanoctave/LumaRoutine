---
id: kb-low-power-modes
title: Low-Power Modes
type: note
domain: embedded
tags: [power, sleep, wakeup]
difficulty: 3
status: draft
prerequisites: [kb-clock-trees-and-plls]
next: [kb-power-budgeting]
verified: false
updated: 2026-12-23
aliases: [sleep modes, Stop mode, Standby mode]
sources: [tb-4-25-low-power-design]
---

# Low-Power Modes

A low-power mode stops some combination of the core clock, peripheral clocks, oscillators and voltage regulator until a wake-up event. The deeper the mode, the less current it draws, the longer it takes to resume, and the more state it loses.

## STM32F446 modes (see RM0390 and PM0214)

| Mode | How entered | What stops | Retained | Wake by | Resumes at |
|---|---|---|---|---|---|
| Sleep | `WFI`/`WFE`, `SLEEPDEEP`=0 | Core clock | Everything | Any enabled interrupt (WFI) or event (WFE) | Next instruction |
| Stop | `SLEEPDEEP`=1, `PDDS`=0 | 1.2 V domain clocks, PLL, HSI, HSE | SRAM and registers | EXTI (external interrupt) lines, including RTC (real-time clock) events | Next instruction, on HSI |
| Standby | `SLEEPDEEP`=1, `PDDS`=1 | 1.2 V regulator off | Backup domain only (and backup SRAM if its regulator is on) | WKUP pins, RTC events, NRST, watchdog reset | Reset vector |

`WFI` means Wait For Interrupt, `WFE` Wait For Event. Current figures depend on voltage, temperature, clock and enabled peripherals; take them from datasheet DS10693.

## Average current

$$I_{avg}=\frac{I_{run}\,t_{run}+I_{sleep}\,t_{sleep}}{t_{run}+t_{sleep}}$$

Illustration with made-up device values: 20 mA for 10 ms each second and 10 µA otherwise gives $(20000\times0.01 + 10\times0.99)/1 \approx 210$ µA. The short active burst dominates, so shortening it matters more than lowering the sleep floor.

## Avoiding the lost wake-up

Check the flag and execute `WFI` with interrupts masked by `PRIMASK`: a pending interrupt still wakes the core, and its handler runs after unmasking.

```text
disable_irq()
if (no work pending) WFI      // wakes even though masked
enable_irq()                  // handler runs here
```

## Pitfalls

- Floating input pins, powered sensors, LEDs and regulator quiescent current often exceed the microcontroller's sleep current.
- A periodic tick interrupt (SysTick) wakes the chip every millisecond; stop it or use tickless idle.
- Forgetting to restore clocks after Stop, so every baud rate is wrong.
- The debugger drops the connection or keeps clocks on. Measure current with the debug probe disconnected.
- On a Nucleo board, measure at the IDD jumper, not the whole board's USB current.
- Not clearing wake-up flags, so the next Standby entry returns immediately.

## Related

- [[power-budgeting]]
- [[rtos-tick-and-tickless]]
- [[clock-trees-and-plls]]
- [[interrupts-vs-polling]]
- [[battery-basics]]
- [[critical-sections]]
