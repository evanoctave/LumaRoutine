---
id: kb-moc-security
title: "Map of content: security"
type: moc
domain: security
tags: [security, moc]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [security map]
sources: [tb-4-26-firmware-security, tb-6-18-security-fundamentals]
---

# Map of content: security

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `security/` directory.

## Thinking about risk

- [[cia-triad]]: open this when you need to say which property a failure would damage.
- [[threat-modeling]]: open this when starting a design that has a network, radio, port or update path.
- [[stride]]: open this when you have a data-flow diagram and need to list threats.
- [[authorized-testing-and-scope]]: open this before probing anything, especially anything you did not build.

## Cryptography building blocks

- [[symmetric-vs-asymmetric-crypto]]: open this when choosing which kind of key a job needs.
- [[hashing-and-macs]]: open this when deciding between a CRC, hash, MAC and signature.
- [[password-hashing]]: open this when anything stores or checks a human password.
- [[random-number-generation]]: open this when you need a key, nonce, salt or token.
- [[side-channel-attacks-overview]]: open this when code compares or computes with a secret.

## Secure code

- [[memory-safety-vulnerabilities]]: open this when classifying a memory bug or judging its severity.
- [[input-validation]]: open this when writing code that accepts external data.
- [[secure-coding-in-c]]: open this when reviewing C that handles lengths, sizes or secrets.
- [[exploit-mitigations]]: open this when choosing hardening flags or explaining a mitigation crash.

## Devices and firmware

- [[secure-boot]]: open this when only approved firmware may run.
- [[firmware-signing]]: open this when building or checking a signed release.
- [[key-storage-and-secure-elements]]: open this when deciding where a secret lives.
- [[debug-port-protection]]: open this before touching readout protection or shipping a board.
- [[rfid-and-nfc-security-basics]]: open this when a tag or card grants access to something.

## Systems and servers

- [[least-privilege]]: open this when a process, task or account wants more access.
- [[ssh-hardening]]: open this when a machine accepts remote logins.
- [[firewall-basics]]: open this when a port is reachable that should not be, or the reverse.
- [[linux-hardening-checklist]]: open this when setting up or auditing a server or Raspberry Pi.

## Suggested reading order

1. [[authorized-testing-and-scope]], [[cia-triad]], [[threat-modeling]], [[stride]].
2. [[memory-safety-vulnerabilities]], [[input-validation]], [[secure-coding-in-c]], [[exploit-mitigations]].
3. [[hashing-and-macs]], [[symmetric-vs-asymmetric-crypto]], [[random-number-generation]], [[password-hashing]].
4. [[firmware-signing]], [[secure-boot]], [[key-storage-and-secure-elements]], [[debug-port-protection]], [[side-channel-attacks-overview]].
5. [[least-privilege]], [[ssh-hardening]], [[firewall-basics]], [[linux-hardening-checklist]], then [[rfid-and-nfc-security-basics]] as needed.

## Textbook chapters

- `tb-4-26-firmware-security`
- `tb-6-18-security-fundamentals`
- `tb-4-15-bootloaders` and `tb-4-16-ota-firmware-updates`
- `tb-1-12-defensive-c-and-coding-standards`
- `tb-1-07-undefined-behavior-and-integer-rules`

## Related reference sheets, procedures and snippets

- Sheets: [[sheet-crc-parameters]], [[sheet-gcc-flags]], [[sheet-linux-commands]], [[sheet-tcp-ip-headers-and-ports]].
- Procedures: [[procedure-firmware-release-checklist]], [[procedure-code-review-checklist]], [[procedure-recover-unresponsive-board]], [[procedure-debug-network-connectivity]].
- Snippets: [[snippet-safe-string-copy]], [[snippet-static-assert]], [[snippet-millis-timeout-wraparound]].
- Terms: [[glossary-security]].

## Related

- [[moc-embedded]]
- [[moc-linux]]
- [[moc-networking]]
- [[moc-c]]
- [[moc-principles]]
