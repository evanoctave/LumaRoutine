---
id: kb-i2c
title: "I2C (Inter-Integrated Circuit) bus"
type: note
domain: embedded
tags: [i2c, serial, protocols]
difficulty: 3
status: draft
prerequisites: [open-drain-vs-push-pull]
next: [i2c-addressing-and-pullups]
verified: false
updated: 2026-12-23
aliases: [I2C, IIC, TWI]
sources: [tb-4-12-i2c]
---

# I2C (Inter-Integrated Circuit) bus

I2C (Inter-Integrated Circuit) is a synchronous, half-duplex, addressed bus on two wires, SDA (data) and SCL (clock). Devices only ever pull a line low; resistors pull it high ([[open-drain-vs-push-pull|open drain]]). The specification is NXP UM10204, which now uses "controller" and "target".

## Transaction

```
S | addr[6:0] R/W | A | data[7:0] | A | ... | P
```

- **S** start: SDA falls while SCL is high. **P** stop: SDA rises while SCL is high.
- Data changes only while SCL is low; it is sampled while SCL is high. Bytes go MSB first.
- **A**: the receiver pulls SDA low on the ninth clock (ACK). Left high is NACK: nobody there, not ready, or, when a controller is reading, "this was the last byte".
- R/W bit: 0 write, 1 read.

A register read is usually write then read joined by a repeated start (Sr), so no other controller can intervene:

```
S addr+W A  reg A  Sr addr+R A  data A  data N  P
```

## Speeds

| Mode | Maximum SCL |
|---|---|
| Standard | 100 kHz |
| Fast | 400 kHz |
| Fast-mode Plus | 1 MHz |

**Clock stretching**: a target may hold SCL low to make the controller wait. The controller must check that SCL really rose.

## Stuck bus

If the controller resets in the middle of a read, the target may still be driving SDA low, waiting for clocks. Recovery: toggle SCL as a GPIO up to nine times until SDA is high, then send a stop.

## Pitfalls

- Configuring the pins push-pull: two devices driving opposite levels short the supply through the pins.
- No pull-ups, or relying on the microcontroller's weak internal ones ([[i2c-addressing-and-pullups]]).
- Waiting on a status flag without a timeout, so a missing device hangs the firmware ([[snippet-millis-timeout-wraparound]]).
- Reading with stop then start when the device requires a repeated start.
- Passing the 7-bit address to an API that expects it shifted left, or the reverse.

## Related

- [[i2c-addressing-and-pullups]]
- [[spi]]
- [[pull-up-pull-down-resistors]]
- [[procedure-debug-i2c-bus]]
- [[linux-userspace-gpio-i2c-spi]]
