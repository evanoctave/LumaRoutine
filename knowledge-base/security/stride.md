---
id: kb-stride
title: "STRIDE threat categories"
type: note
domain: security
tags: [security, threat-model, stride]
difficulty: 2
status: draft
prerequisites: [kb-threat-modeling]
next: [kb-input-validation]
verified: false
updated: 2026-12-23
aliases: [STRIDE]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# STRIDE threat categories

STRIDE is a Microsoft mnemonic for six kinds of threat. Use it as a prompt: for every component and every data flow that crosses a trust boundary, ask whether each of the six can happen.

| Letter | Threat | Property violated | Device example | Usual answer |
|---|---|---|---|---|
| S | Spoofing | Authenticity | A fake controller sends commands | Keys, certificates, MACs |
| T | Tampering | Integrity | Flash or a message is altered | Signatures, MACs, write protection |
| R | Repudiation | Non-repudiation | "I never sent that unlock" | Logs that the actor cannot edit, signatures |
| I | Information disclosure | Confidentiality | Keys read over the debug port | Encryption, readout protection |
| D | Denial of service | Availability | Flooding exhausts a queue | Bounds, rate limits, watchdog |
| E | Elevation of privilege | Authorisation | Buffer overflow runs attacker code | Least privilege, memory safety |

(MAC: message authentication code.)

Worked row for a UART (universal asynchronous receiver/transmitter) console on a fielded device:

| Threat | Question | Decision |
|---|---|---|
| S | Does it require a credential? | Disable in release builds |
| T | Can it write memory or settings? | Remove raw memory commands |
| I | Does the boot log print secrets? | Log no keys or passwords |
| D | Can input overrun the line buffer? | Fixed length, drop excess |
| E | Does any command jump to an address? | Delete it |

## Pitfalls

- Filling every cell for every box. Concentrate on trust boundaries; internal calls between equally trusted modules rarely need rows.
- Stopping at classification. A category is not a finding until it has an asset, an attack path and a decision.
- Treating authentication as authorisation. A genuine user still may not be allowed to do everything.
- Skipping repudiation on devices that actuate something physical, where "who commanded this" matters after an incident.

## Related

- [[threat-modeling]]
- [[cia-triad]]
- [[least-privilege]]
- [[input-validation]]
- [[memory-safety-vulnerabilities]]
- [[debug-port-protection]]
