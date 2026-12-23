---
id: kb-moc-embedded
title: "Map of content: Embedded systems"
type: moc
domain: embedded
tags: [embedded, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [Embedded map, firmware map]
sources: [tb-4-01-microcontroller-architecture]
---

# Map of content: Embedded systems

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `embedded/` directory.

## Suggested reading order

Registers and pins, then interrupts, then timing and analog, then data movement, then system behaviour (clocks, reset, memory, updates), and last architecture and quality. The sections below follow that order.

## Registers and pins

- [[memory-mapped-io]]: open this when a register read or write does nothing, or you need the address model.
- [[register-access-patterns]]: open this when changing one field or clearing a flag without breaking others.
- [[gpio-modes]]: open this when configuring a pin.
- [[pull-up-pull-down-resistors]]: open this when an input floats or you are sizing a resistor.
- [[open-drain-vs-push-pull]]: open this when several devices share a wire or levels differ.
- [[debouncing]]: open this when one button press registers several times.

## Interrupts and concurrency

- [[interrupts-vs-polling]]: open this when deciding how to notice an event.
- [[isr-design-rules]]: open this when writing or reviewing a handler.
- [[nvic]]: open this when an interrupt never fires or preempts wrongly.
- [[critical-sections]]: open this when main code and a handler share data.

## Timing, analog and data movement

- [[timers-and-counters]]: open this when computing prescaler and reload values.
- [[pwm]]: open this when dimming, motor drive or servo signals.
- [[input-capture]]: open this when measuring frequency or pulse width.
- [[adc-basics]]: open this when reading a voltage or explaining noisy readings.
- [[dac-basics]]: open this when generating a voltage or waveform.
- [[dma]]: open this when streaming data without loading the processor.

## Clocks, reset and power

- [[clock-trees-and-plls]]: open this when timing is off by a constant factor.
- [[reset-sources]]: open this when the board restarts and you need to know why.
- [[brown-out-detection]]: open this when resets or corruption follow supply dips.
- [[watchdog-timers]]: open this when the system must recover from hangs.
- [[low-power-modes]]: open this when battery life matters.

## Boot, update and storage

- [[bootloaders]]: open this when something must run before the application.
- [[firmware-update-strategies]]: open this when a field update must not brick the device.
- [[flash-memory-and-wear]]: open this when erasing or writing internal flash.
- [[nonvolatile-storage]]: open this when settings must survive power loss.

## Architecture and quality

- [[superloop-architecture]]: open this when structuring firmware without an operating system.
- [[event-driven-firmware]]: open this when the main loop is becoming a tangle of flags.
- [[hardware-abstraction-layers]]: open this when separating logic from registers.
- [[firmware-testing-strategies]]: open this when testing without, or with, a board.
- [[misra-c-overview]]: open this when a project asks for MISRA C (Motor Industry Software Reliability Association guidelines).
- [[defensive-firmware-programming]]: open this when guarding against bad inputs and impossible states.
- [[error-handling-in-firmware]]: open this when deciding what happens when something fails.
- [[stack-usage-analysis]]: open this when sizing stacks or chasing random corruption.

## Textbook chapters

- `tb-4-01-microcontroller-architecture`
- `tb-4-02-bare-metal-programming-and-startup`
- `tb-4-03-memory-mapped-io-and-registers`
- `tb-4-04-gpio`
- `tb-4-05-interrupts-and-exceptions`
- `tb-4-06-timers-and-pwm`
- `tb-4-07-adc-and-dac`
- `tb-4-08-dma`
- `tb-4-09-watchdogs-and-fault-handling`
- `tb-4-15-bootloaders`
- `tb-4-16-ota-firmware-updates`
- `tb-4-19-stm32-development`
- `tb-4-21-hal-and-driver-design`
- `tb-4-22-firmware-architecture-patterns`
- `tb-4-23-firmware-testing`
- `tb-4-25-low-power-design`

## Reference sheets

- [[sheet-stm32f446-memory-map-and-peripherals]]
- [[sheet-arm-cortex-m-registers]]
- [[sheet-atmega328p-registers]]
- [[sheet-serial-protocol-comparison]]
- [[sheet-electronics-formulas]]

## Procedures

- [[procedure-new-board-bring-up]]
- [[procedure-debug-hardfault]]
- [[procedure-debug-timing-jitter]]
- [[procedure-debug-stack-overflow]]
- [[procedure-recover-unresponsive-board]]
- [[procedure-read-a-reference-manual]]
- [[procedure-read-a-datasheet]]
- [[procedure-firmware-release-checklist]]

## Snippets

- [[snippet-bit-set-clear-toggle]]
- [[snippet-bit-field-extract-insert]]
- [[snippet-millis-timeout-wraparound]]
- [[snippet-debounce-counter]]
- [[snippet-circular-index]]
- [[snippet-switch-state-machine]]
- [[snippet-static-assert]]

## Neighbouring maps

- [[moc-protocols]]
- [[moc-rtos]]
- [[moc-electronics]]
- [[moc-architecture]]
- [[moc-debugging]]
- [[moc-c]]
