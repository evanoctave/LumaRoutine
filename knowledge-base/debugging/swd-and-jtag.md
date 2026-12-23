---
id: kb-swd-and-jtag
title: "SWD and JTAG"
type: note
domain: debugging
tags: [debugging, swd, jtag, swo, cortex-m]
difficulty: 2
status: draft
prerequisites: [kb-arm-cortex-m-overview]
next: [kb-openocd-and-debug-probes]
verified: false
updated: 2026-12-23
aliases: [Serial Wire Debug, JTAG]
sources: [tb-4-19-stm32-development, tb-3-09-debugging-tools-and-methodology]
---

# SWD and JTAG

**JTAG** (Joint Test Action Group, IEEE 1149.1) and **SWD** (Serial Wire Debug, Arm) are the wired interfaces a debug probe uses to halt a processor, read and write memory and registers, and program flash. SWD is Arm's two-wire alternative. JTAG uses more pins but can daisy-chain several devices and do boundary scan for board testing.

| | SWD | JTAG |
|---|---|---|
| Signals | SWDIO, SWCLK | TMS, TCK, TDI, TDO, optional TRST |
| Trace output | Optional SWO (Serial Wire Output) pin | TDO is in use, so no SWO at the same time |
| Daisy chain | No | Yes |
| Typical use | Cortex-M programming and debug | FPGAs, multi-device boards, larger processors |

## STM32F446 default debug pins (RM0390, GPIO chapter)

| Pin | SWD | JTAG |
|---|---|---|
| PA13 | SWDIO | JTMS |
| PA14 | SWCLK | JTCK |
| PA15 | | JTDI |
| PB3 | SWO | JTDO |
| PB4 | | NJTRST |

A probe also needs ground, usually senses the target voltage (VTref) and ideally drives the reset line (NRST). The probe does not necessarily power the target.

## What you get while halted or running

Halt, step, breakpoints and watchpoints ([[gdb-watchpoints-and-breakpoints]]), and memory access while the core runs. SWO carries ITM (Instrumentation Trace Macrocell) messages: much cheaper than a blocking UART print ([[printf-debugging-and-logging]]). QEMU does not exercise any of this wiring.

## Pitfalls

- Reconfiguring PA13 or PA14 as ordinary pins, typically by writing a whole GPIO mode register. The probe then loses the chip. Recover by connecting under reset.
- Low-power modes or disabled debug clocks that drop the connection ([[low-power-modes]]).
- Long jumper wires with a fast SWD clock give intermittent errors. Lower the adapter speed, shorten wires, add ground.
- Ground missing between probe and target.
- Shipping a product with the debug port open. See [[debug-port-protection]].

## Related

- [[openocd-and-debug-probes]]
- [[remote-debugging-with-gdb]]
- [[semihosting]]
- [[procedure-recover-unresponsive-board]]
- [[debug-port-protection]]
