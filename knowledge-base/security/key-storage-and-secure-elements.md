---
id: kb-key-storage-and-secure-elements
title: "Key storage and secure elements"
type: note
domain: security
tags: [security, keys, hardware, secure-element]
difficulty: 3
status: draft
prerequisites: [kb-symmetric-vs-asymmetric-crypto]
next: [kb-debug-port-protection]
verified: false
updated: 2026-12-23
aliases: [secure element, TPM, HSM, TrustZone]
sources: [tb-4-26-firmware-security]
---

# Key storage and secure elements

A key is only as safe as the place it lives and the code that can reach it. The goal is that software can **use** a key without being able to **export** it, and that breaking one device does not break the others.

| Storage | Protects against | Weakness |
|---|---|---|
| Constant in the firmware image | Nothing much | In every binary and update file |
| Internal flash with readout protection | Casual dumping | Any code on the device can read it; lab attacks |
| One-time programmable (OTP) memory or eFuses | Rewriting; eFuses can also be read-locked on some chips | Not automatically secret |
| Trusted execution environment (Arm TrustZone) | Compromise of the non-secure application | Depends on secure-side code quality |
| Secure element (external tamper-resistant chip) | Extraction, many physical attacks | Bus between it and the host can be probed or misused |
| TPM (Trusted Platform Module) / HSM (hardware security module) | Same idea for computers / signing servers | Cost, integration |

The STM32F446 has a small OTP area (base `FLASH_OTP_BASE`, `0x1FFF7800`): once written it cannot be erased, but it is **readable by software**, so it is not a key vault. The 96-bit unique ID at `UID_BASE` (`0x1FFF7A10`) is an identifier, **not a secret**.

Good practice: per-device keys provisioned at manufacture; separate keys per purpose (derive with HKDF, the HMAC-based key derivation function of RFC 5869); public keys for verification on the device and private keys only off it; erase working copies from RAM after use ([[secure-coding-in-c]]).

A secure element answers "can the key be copied?", not "can it be misused?": compromised firmware can still ask it to sign.

## Pitfalls

- One fleet-wide symmetric key.
- Deriving a "secret" from the unique ID or MAC address with an algorithm in the firmware.
- Keys in source control, logs, crash dumps or test fixtures.
- No plan to revoke or rotate.

## Related

- [[debug-port-protection]]
- [[secure-boot]]
- [[firmware-signing]]
- [[side-channel-attacks-overview]]
- [[nonvolatile-storage]]
- [[random-number-generation]]
