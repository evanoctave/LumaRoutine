---
id: kb-rfid-and-nfc-security-basics
title: "RFID and NFC security basics"
type: note
domain: security
tags: [security, rfid, nfc, wireless]
difficulty: 2
status: draft
prerequisites: [kb-cia-triad]
next: [kb-authorized-testing-and-scope]
verified: false
updated: 2026-12-23
aliases: [RFID, NFC, access cards]
sources: [tb-4-27-wireless-and-embedded-networking]
---

# RFID and NFC security basics

Radio-frequency identification (RFID) reads data from a tag by radio; passive tags are powered by the reader's field. Near-field communication (NFC) is a set of standards built on 13.56 MHz RFID. The key security fact: **a tag that only reports an identifier proves nothing**, because the identifier can be read and copied.

| Band | Typical standards and uses | Note |
|---|---|---|
| Low frequency, about 125 kHz | Older access badges | Usually broadcast a fixed ID with no authentication |
| High frequency, 13.56 MHz | ISO/IEC 14443 (cards, NFC), ISO/IEC 15693 | Ranges from no security to strong mutual authentication |
| Ultra-high frequency, about 860-960 MHz | Inventory tags | Long range; not designed for authentication |

| Attack | Meaning | Defence |
|---|---|---|
| Cloning | Copy ID or data to another card or emulator | Cryptographic challenge-response |
| Eavesdropping | Record the exchange | Encrypted session |
| Replay | Resend a recording | Fresh nonces |
| Relay | Forward traffic live between a distant card and reader | Distance bounding, user confirmation, shielding; encryption alone does not help |
| Data tampering | Rewrite tag contents | Lock bits, signed or MACed data |

MIFARE Classic's proprietary CRYPTO1 cipher has been publicly broken since 2008; do not use it for access control. Parts with AES-based authentication (for example the MIFARE DESFire family) exist for that job, with per-card keys diversified from a master key kept in the reader's secure element.

For a hobby NFC project: treat the UID (unique identifier) as a username, never a password, and keep authorisation on the back end where it can be revoked.

## Pitfalls

- Door access that checks only the UID.
- Trusting NDEF (NFC Data Exchange Format) records, such as URLs, from an unknown tag: validate them like any input.
- One key for every card.
- Reading or cloning cards you do not own or have no written permission to test ([[authorized-testing-and-scope]]).

## Related

- [[authorized-testing-and-scope]]
- [[hashing-and-macs]]
- [[key-storage-and-secure-elements]]
- [[input-validation]]
- [[bluetooth-le-basics]]
