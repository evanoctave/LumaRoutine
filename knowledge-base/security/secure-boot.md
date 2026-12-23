---
id: kb-secure-boot
title: "Secure boot"
type: note
domain: security
tags: [security, firmware, boot, root-of-trust]
difficulty: 3
status: draft
prerequisites: [kb-bootloaders, kb-firmware-signing]
next: [kb-debug-port-protection]
verified: false
updated: 2026-12-23
aliases: [chain of trust, verified boot]
sources: [tb-4-26-firmware-security, tb-4-15-bootloaders]
---

# Secure boot

Secure boot means each boot stage **verifies the next one before running it**, starting from a root of trust that cannot be modified in the field. The result is that only firmware approved by the holder of the signing key executes.

```mermaid
flowchart LR
  R[Immutable first stage<br/>ROM or locked flash<br/>holds public key] -->|verify signature| B[Updatable bootloader]
  B -->|verify signature| A[Application]
  A -. verify fails .-> F[Recovery or safe halt]
```

Required parts:

1. **Immutable code and public key.** If an attacker can rewrite the verifier, nothing else matters.
2. **Signature check** over the whole image and its metadata: length, version, target hardware.
3. **Anti-rollback**: refuse versions older than a monotonic minimum, or an old vulnerable signed image can be reinstalled.
4. **Locked side doors**: debug port and vendor bootloader ([[debug-port-protection]]).
5. **A defined failure path** that does not brick the device.

Secure boot is not **measured boot**, which records hashes (for example in a Trusted Platform Module, TPM) for later attestation without necessarily blocking. It is also not firmware encryption, which is about confidentiality.

On the STM32F446, the reference manual RM0390 gives building blocks rather than a turnkey feature: flash sector write protection and readout protection (RDP) level 2 can make your first stage in sector 0 immutable, permanently. Some microcontrollers instead verify in boot ROM with key hashes in one-time fuses (ESP32 secure boot; see the ESP-IDF security guide for your exact chip).

## Pitfalls

- Checking only a CRC or an unsigned hash.
- Verifying one copy of the image and executing another (time-of-check to time-of-use), for example verifying external flash that can change afterwards.
- Jumping to addresses taken from an unverified header.
- Burning fuses or setting irreversible protection on your only board. Rehearse on a part you can lose.

## Related

- [[firmware-signing]]
- [[bootloaders]]
- [[firmware-update-strategies]]
- [[debug-port-protection]]
- [[key-storage-and-secure-elements]]
- [[flash-memory-and-wear]]
