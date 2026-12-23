---
id: kb-procedure-recover-unresponsive-board
title: "Procedure: recover an unresponsive board"
type: procedure
domain: embedded
tags: [procedure, recovery, swd, bootloader]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [bricked board recovery]
sources: [tb-4-19-stm32-development, tb-4-15-bootloaders]
---

# Procedure: recover an unresponsive board

## When to use
A board no longer runs or the debugger cannot connect, often right after flashing. Common firmware causes: SWD (Serial Wire Debug) pins reconfigured, immediate low-power mode, a bad clock setup, a reset loop.

## What you need
ST-LINK or other probe, multimeter, scope, a known-good cable, a known-good image. STM32 details below assume STM32F446.

Safety: 3.3 V only on I/O; power from one source at a time, never mains.

## Decision path
```mermaid
flowchart TD
  A["Board dead"] --> B{"3.3 V rail and NRST ok?"}
  B -->|no| P["Power rail procedure"]
  B -->|yes| C{"Probe connects normally?"}
  C -->|yes| R["Reflash known-good image"]
  C -->|no| D{"Connect under reset works?"}
  D -->|yes| R
  D -->|no| E{"BOOT0 high then connect works?"}
  E -->|yes| R
  E -->|no| F["Cable, probe, hardware damage"]
```

## Steps
1. **Basics.** Another USB cable (data-capable) and port. Measure 3.3 V and NRST. Healthy: stable rail, NRST high. A pulsing NRST: watchdog or supply.
2. **Probe check:** `st-info --probe` or `openocd -f board/st_nucleo_f4.cfg`. Healthy: chip identified. No probe found at all: host driver, permissions, cable. On a Nucleo, check that the jumpers connecting the ST-LINK to the target are fitted (UM1724).
3. **Connect under reset**, holding reset so your firmware cannot run first: `st-flash --connect-under-reset erase`, or in STM32CubeProgrammer `-c port=SWD mode=UR`. In OpenOCD add `-c "reset_config srst_only srst_nogate connect_assert_srst"` (needs NRST wired). Lower the SWD speed.
4. **Boot from system memory:** drive BOOT0 high and reset. The factory bootloader runs instead of your flash, so SWD usually attaches. Erase, then return BOOT0 low.
5. **Mass erase** if needed: `st-flash erase`, or in OpenOCD `reset halt` then `stm32f4x mass_erase 0`. This destroys all flash contents, including calibration data you stored there.
6. **Read protection:** lowering level 1 to 0 mass-erases the chip. Level 2 is permanent; nothing recovers debug access ([[debug-port-protection]]).
7. **Flash a minimal blink** and confirm it runs after a power cycle.
8. **Find the cause** before reflashing your firmware. Check: PA13/PA14 reused as GPIO; sleep or standby entered at start-up; watchdog with a short period; wrong clock or regulator settings; vector table or linker address wrong. Log the reset flags in `RCC->CSR` then clear them with `RMVF` ([[reset-sources]]).
9. **Prevent:** a short start-up delay before reconfiguring debug pins or sleeping, and a bootloader entry that does not depend on the application ([[bootloaders]]).

## Common dead ends
- Retrying the same command without changing how the target starts.
- Declaring the chip dead before trying a second probe and cable.

## Pitfalls
- Writing option bytes by experiment.
- A shorted GPIO load drags the rail down; disconnect external wiring first.

## Related
[[swd-and-jtag]], [[openocd-and-debug-probes]], [[low-power-modes]], [[watchdog-timers]], [[flash-memory-and-wear]], [[procedure-debug-power-rail]]
