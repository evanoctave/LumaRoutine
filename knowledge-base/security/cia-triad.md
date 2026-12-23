---
id: kb-cia-triad
title: "CIA triad"
type: note
domain: security
tags: [security, fundamentals, cia]
difficulty: 1
status: draft
prerequisites: []
next: [kb-threat-modeling, kb-stride]
verified: false
updated: 2026-12-23
aliases: [confidentiality integrity availability]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# CIA triad

The CIA triad names the three properties a security design protects: **confidentiality** (only authorised parties can read), **integrity** (data and code cannot be changed without that being detected or prevented) and **availability** (the system does its job when needed). It is a checklist for asking "what would be bad here?" before choosing any mechanism. (CIA is unrelated to any agency.)

| Property | Firmware example of a failure | Typical mechanism |
|---|---|---|
| Confidentiality | Flash image with secrets read out over the debug port | Encryption, access control, readout protection |
| Integrity | Modified update image is accepted and run | Digital signature, message authentication code (MAC) |
| Availability | One malformed packet resets the device in a loop | Input limits, watchdog, rate limits, redundancy |

Two neighbouring properties are usually needed too: **authenticity** (the data really comes from who it claims) and **non-repudiation** (the sender cannot later deny it).

The priorities differ per system. A motor controller usually ranks integrity and availability far above confidentiality: a secret sensor reading matters less than a command that must be genuine and timely. A password manager ranks confidentiality first. Write the ranking down, because mechanisms trade one for another: locking out a user after failed logins protects confidentiality and hands an attacker a way to deny availability.

## Pitfalls

- Treating "it is encrypted" as integrity. Unauthenticated encryption can be modified in transit; use an authenticated mode (see [[symmetric-vs-asymmetric-crypto]]).
- Treating a checksum or cyclic redundancy check (CRC) as integrity against an attacker. A CRC detects accidents only; anyone can recompute it ([[hashing-and-macs]]).
- Ignoring availability because it "is not security". For a physical product it is often the property with safety consequences; see [[fail-fast-vs-fail-safe]].
- Protecting data in transit and leaving the same data readable at rest or in logs.

## Related

- [[threat-modeling]]
- [[stride]]
- [[hashing-and-macs]]
- [[defense-in-depth]]
- [[moc-security]]
