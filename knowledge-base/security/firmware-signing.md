---
id: kb-firmware-signing
title: "Firmware signing"
type: note
domain: security
tags: [security, firmware, signature, release]
difficulty: 3
status: draft
prerequisites: [kb-symmetric-vs-asymmetric-crypto, kb-hashing-and-macs]
next: [kb-secure-boot]
verified: false
updated: 2026-12-23
aliases: [image signing, code signing]
sources: [tb-4-26-firmware-security, tb-4-16-ota-firmware-updates]
---

# Firmware signing

Firmware signing attaches a **digital signature** to a release image: the build side signs with a private key, and the device verifies with the matching public key. A valid signature proves the image was approved by the key holder and was not altered. The device holds no secret, so dumping one unit does not let anyone sign.

Host-side ECDSA (Elliptic Curve Digital Signature Algorithm) on the NIST P-256 curve with SHA-256, using the `openssl` command line tool:

```sh
openssl ecparam -name prime256v1 -genkey -noout -out sign.key
openssl ec -in sign.key -pubout -out sign.pub
openssl dgst -sha256 -sign sign.key -out app.sig app.bin
openssl dgst -sha256 -verify sign.pub -signature app.sig app.bin
```

The signature produced here is DER (Distinguished Encoding Rules) encoded, so its length varies; many embedded libraries expect the raw 64-byte `r || s` form for P-256. Check which your verifier wants. Ed25519 (RFC 8032) is a common alternative with a fixed 64-byte signature and 32-byte public key.

What must be covered by the signature:

| Field | Why |
|---|---|
| Image bytes and exact length | No appended or truncated code |
| Version | Anti-rollback |
| Hardware or product identifier | No installing a sibling product's image |
| Load address or slot, if meaningful | No relocation tricks |

Key handling: keep the release private key offline or in a hardware security module, use a different key for development, never commit it, and decide before shipping how a key is rotated or revoked (for example several public key slots).

## Pitfalls

- Signing the image but leaving the version or length outside the signed data.
- Using a shared-key MAC (message authentication code): every device can then forge updates.
- Shipping the development public key in production.
- Verifying while downloading and not again from the bytes that will execute.
- Losing the private key. There is no recovery for locked devices.

## Related

- [[secure-boot]]
- [[hashing-and-macs]]
- [[symmetric-vs-asymmetric-crypto]]
- [[firmware-update-strategies]]
- [[procedure-firmware-release-checklist]]
- [[semantic-versioning]]
