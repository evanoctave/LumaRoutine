---
id: kb-procedure-debug-i2c-bus
title: "Procedure: debug an I2C bus"
type: procedure
domain: embedded
tags: [procedure, i2c, serial-bus]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [I2C triage]
sources: [tb-4-12-i2c, tb-5-14-test-equipment-oscilloscopes-logic-analyzers]
---

# Procedure: debug an I2C bus

## When to use
An I2C (Inter-Integrated Circuit) device does not acknowledge, reads return 0xFF, or the bus is stuck busy.

## What you need
Scope (for levels and rise time), logic analyzer with an I2C decoder, multimeter, the device datasheet.

Safety: check the device's supply and I/O voltage; do not pull a 3.3 V-only part up to 5 V ([[level-shifting]]).

## Decision path
```mermaid
flowchart TD
  A["I2C failing"] --> B{"Both lines idle high?"}
  B -->|no| C["Pull-ups, power, stuck device"]
  B -->|yes| D{"Address byte ACKed?"}
  D -->|no| E["Address, wiring, power, reset"]
  D -->|yes| F{"Data correct?"}
  F -->|no| G["Register protocol, repeated start"]
  F -->|intermittently| H["Rise time, speed, noise"]
```

## Steps
1. **Idle levels.** With no transfer, measure SCL and SDA. Healthy: both at the pull-up voltage. Both near 0 V: missing pull-ups or bus unpowered. One held low: step 2.
2. **Stuck SDA** usually means a target was interrupted mid-byte. Drive SCL as an open-drain output, send up to 9 clock pulses until SDA goes high, then generate a STOP (bus clear, UM10204). Healthy: both lines high. SCL held low: a device is clock stretching or dead; power-cycle devices one at a time.
3. **Check pull-ups** with power off: resistance from each line to the rail. Healthy: typically a few kilohms. Modules in parallel each add pull-ups; too low and devices cannot reach a valid low. For 3.3 V, 3 mA sink and 0.4 V low: $R_{min} = (3.3-0.4)/0.003 \approx 967\ \Omega$.
4. **Capture the address byte.** Healthy: START, 7 address bits, R/W bit, ACK (SDA low on the ninth clock). NACK: compare the address in both forms. A 7-bit address `0x68` appears on the wire as `0xD0` (write) or `0xD1` (read); some APIs want 7 bits, STM32 HAL wants it already shifted.
5. **Scan the bus** (from a Linux host: `i2cdetect -y 1`; scanning can disturb some devices). Healthy: the expected address answers. Nothing: check device power, ground, reset and enable pins.
6. **Register read.** Healthy: write register index, repeated START, read, NACK on the last byte, STOP. Wrong data: check auto-increment rules and multi-byte order ([[serialization-and-byte-order]]).
7. **Measure rise time** between 30 % and 70 % of the supply. Limits: 1000 ns at 100 kHz, 300 ns at 400 kHz. It is about $t_r = 0.847\,R_p C_b$; 4.7 kilohm with 100 pF gives about 398 ns, too slow for 400 kHz. Use a smaller resistor, shorter wires or a lower speed.
8. **Controller state.** If the lines are idle high but the peripheral reports busy, reset the peripheral per the reference manual and errata.

## Common dead ends
- Changing addresses at random instead of looking at the ninth clock.
- Trusting a decoder whose threshold hides a slow edge; look at the analog waveform.

## Pitfalls
- Push-pull GPIO on SDA or SCL: contention instead of ACK ([[open-drain-vs-push-pull]]).
- No timeout on flag polling, so one stuck device hangs the firmware.
- Two devices with the same fixed address on one bus.

## Related
[[i2c]], [[i2c-addressing-and-pullups]], [[logic-analyzer-basics]], [[linux-userspace-gpio-i2c-spi]], [[procedure-measure-with-oscilloscope]], [[sheet-serial-protocol-comparison]]
