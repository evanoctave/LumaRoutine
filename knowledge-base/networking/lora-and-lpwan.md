---
id: kb-lora-and-lpwan
title: "LoRa and LPWAN"
type: note
domain: networking
tags: [networking, wireless, lora, iot]
difficulty: 3
status: draft
prerequisites: [kb-bluetooth-le-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [LoRaWAN, low-power wide-area network]
sources: [tb-4-27-wireless-and-embedded-networking]
---

# LoRa and LPWAN

A low-power wide-area network (LPWAN) trades data rate for range and battery life: a sensor sends a few bytes occasionally over kilometres. **LoRa** is Semtech's chirp-spread-spectrum radio modulation. **LoRaWAN** is a network protocol on top of it, where end devices talk to gateways that forward to a network server. NB-IoT and LTE-M are the cellular alternatives, run by operators.

## Spreading factor

Spreading factor SF (7 to 12) and bandwidth BW set the symbol duration $T_{sym} = 2^{SF}/BW$. Each step up in SF doubles symbol time, improving sensitivity at the cost of airtime, energy and channel occupancy.

## Time on air

From the Semtech SX1276/77/78/79 datasheet, with payload $PL$ bytes, coding rate $CR$ = 1..4 (meaning 4/5..4/8), $CRC$ = 1 if on, $IH$ = 1 for implicit header, $DE$ = 1 for low data rate optimization:

$$n_{payload} = 8 + \max\left(\left\lceil\frac{8PL - 4SF + 28 + 16\,CRC - 20\,IH}{4(SF - 2DE)}\right\rceil (CR+4),\ 0\right)$$

$$T_{air} = (n_{preamble} + 4.25 + n_{payload})\,T_{sym}$$

Computed for $PL$ = 12, 125 kHz, $CR$ = 1, 8 preamble symbols, explicit header, CRC on:

| SF | $T_{sym}$ | Time on air |
|---|---|---|
| 7 | 1.024 ms | 41.2 ms |
| 9 | 4.096 ms | 144.4 ms |
| 12 (DE = 1) | 32.768 ms | 1155.1 ms |

## LoRaWAN device classes

| Class | Downlink opportunity | Power |
|---|---|---|
| A | Two short windows after each uplink | lowest |
| B | Also scheduled slots synchronized by beacons | middle |
| C | Receiving almost always | highest |

## Regulation

Sub-GHz licence-free bands are regional (for example EU868 and US915), with limits on transmit power and on duty cycle or dwell time. Check the rules and the LoRaWAN regional parameters for your country before transmitting.

## Pitfalls

- Using SF12 "to be safe": about 28 times the airtime of SF7 in the table, so far more energy and collisions.
- Designing for frequent downlinks or firmware images over Class A.
- Confusing raw point-to-point LoRa with LoRaWAN. Raw LoRa gives no addressing, encryption or retries ([[acknowledgement-and-retry]]).
- Transmitting without an antenna, which can damage the radio front end.
- Both ends using different SF, bandwidth, frequency or sync word, and receiving nothing.
- Quoting line-of-sight range records for an indoor deployment.

## Related

[[bluetooth-le-basics]] · [[wifi-basics]] · [[low-power-modes]] · [[battery-basics]] · [[power-budgeting]] · [[decibels]] · [[crc]] · [[mqtt]] · [[moc-networking]]
