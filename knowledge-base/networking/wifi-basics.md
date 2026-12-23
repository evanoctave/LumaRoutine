---
id: kb-wifi-basics
title: "Wi-Fi basics"
type: note
domain: networking
tags: [networking, wireless, wifi, esp32]
difficulty: 2
status: draft
prerequisites: [kb-ethernet-and-mac]
next: [kb-mdns-and-service-discovery]
verified: false
updated: 2026-12-23
aliases: [IEEE 802.11, wireless LAN]
sources: [tb-4-27-wireless-and-embedded-networking]
---

# Wi-Fi basics

Wi-Fi is the family of IEEE 802.11 wireless local-area network standards. A **station** (laptop, microcontroller) associates with an **access point** (AP) identified by a network name (SSID); above that link it uses ordinary IP, so [[dhcp]], [[dns]] and [[sockets-api|sockets]] work as on [[ethernet-and-mac|Ethernet]]. The medium is shared and half-duplex: stations listen before sending and back off (CSMA/CA, carrier-sense multiple access with collision avoidance).

## Joining a network

```text
scan -> authenticate -> associate -> 4-way key handshake (WPA2/WPA3) -> DHCP -> IP usable
```

"Connected to the AP" and "has an IP address" are separate events. In ESP-IDF they are `WIFI_EVENT_STA_CONNECTED` and `IP_EVENT_STA_GOT_IP`; open sockets only after the second.

## 2.4 GHz channels

Channel $n$ (1 to 13) is centred at $2412 + 5(n-1)$ MHz, while a transmission is about 20 MHz wide, so neighboring channel numbers overlap. Channels 1, 6 and 11 do not overlap each other. The allowed channels depend on the country. The original ESP32 (ESP32-WROOM-32 modules) supports 802.11 b/g/n on 2.4 GHz only.

## Security modes

| Mode | Note |
|---|---|
| Open, WEP, WPA with TKIP | Do not use |
| WPA2-Personal | Shared passphrase; a captured handshake allows offline guessing |
| WPA3-Personal (SAE) | Resists offline dictionary guessing |
| WPA2/WPA3-Enterprise | Per-user credentials through 802.1X |

## Signal strength

Received signal strength (RSSI) is in dBm, a logarithmic unit ([[decibels]]): 3 dB is about a factor of 2 in power, 10 dB a factor of 10. In free space the loss is

$$L_{dB} = 20\log_{10}(d_{km}) + 20\log_{10}(f_{MHz}) + 32.44$$

which gives about 80 dB at 100 m and 2.4 GHz. Walls, bodies and metal add to it, and doubling distance adds 6 dB even in free space.

## Pitfalls

- Trying to join a 5 GHz-only network with a 2.4 GHz-only part.
- Assuming the link stays up. Handle the disconnect event and reconnect with [[retry-with-backoff]].
- Sizing the power supply for average current. Transmit bursts draw far more and cause brown-out resets ([[brown-out-detection]], [[decoupling-capacitors]]); take peak figures from the module datasheet.
- Covering the printed-circuit antenna with copper, metal or an enclosure ([[pcb-layout-basics]]).
- Ignoring modem power save, which adds receive latency.
- Hard-coding the passphrase in firmware committed to Git ([[key-storage-and-secure-elements]]).
- "Client isolation" on guest networks blocks device-to-device traffic even though Internet access works.

## Related

[[ethernet-and-mac]] · [[dhcp]] · [[ip-addressing-and-subnetting]] · [[bluetooth-le-basics]] · [[lora-and-lpwan]] · [[low-power-modes]] · [[mqtt]] · [[moc-networking]]
