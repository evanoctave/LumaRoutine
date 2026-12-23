---
id: kb-threat-modeling
title: "Threat modeling"
type: note
domain: security
tags: [security, design, threat-model]
difficulty: 2
status: draft
prerequisites: [kb-cia-triad]
next: [kb-stride]
verified: false
updated: 2026-12-23
aliases: [threat model, attack surface analysis]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# Threat modeling

Threat modeling is writing down, before or during design, **what you are protecting, from whom, through which entry points, and what you will do about each risk**. The output is a short document and a list of work items, not a proof of security.

Four questions drive it:

1. What are we building? Draw the data flow and mark each **trust boundary**: a line where data or control passes from something less trusted to something more trusted.
2. What can go wrong? Walk each boundary with [[stride]].
3. What will we do? Mitigate, eliminate the feature, transfer the risk, or accept it in writing.
4. Did we do a good job? Test the mitigations and revisit when the design changes.

```text
 phone app --BLE--> | radio stack -> command handler | --> motor driver
 update server ---> | bootloader  -> flash          |
 bench person ----> | UART console, SWD debug port  |
                    ^ trust boundary (the device enclosure and firmware)
```

State the attacker explicitly, because it decides the cost of the defence:

| Attacker | Can do | Example defence |
|---|---|---|
| Remote | Send any bytes to a network or radio interface | Authentication, [[input-validation]] |
| Nearby | Sniff and replay radio traffic | Encrypted, authenticated sessions with freshness |
| Has the device briefly | Use connectors and buttons | Locked debug port, no default password |
| Has the device and lab time | Open it, probe, glitch | [[key-storage-and-secure-elements]], per-device keys |

A one-page table with columns *asset, entry point, threat, mitigation, status* is enough for a student project. Rank by impact and likelihood; fix cheap high-impact items first.

## Pitfalls

- Listing mechanisms ("we use TLS") with no threat they answer.
- Forgetting the maintenance paths: factory test commands, debug consoles, the update channel.
- Assuming one secret shared by every unit stays secret: extracting one device breaks the fleet.
- Doing it once. A new radio, port or cloud feature adds a boundary.

## Related

- [[stride]]
- [[cia-triad]]
- [[defense-in-depth]]
- [[debug-port-protection]]
- [[secure-boot]]
- [[architecture-decision-records]]
