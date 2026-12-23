---
id: kb-authorized-testing-and-scope
title: "Authorized testing and scope"
type: note
domain: security
tags: [security, ethics, law, testing]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [rules of engagement, legal testing, responsible disclosure]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# Authorized testing and scope

Security testing is legitimate only with **permission from the owner of the system, for a stated scope, obtained before you start**. Without it, the same commands can be a crime, whatever your intent. In the United States the main federal statute is the Computer Fraud and Abuse Act (18 U.S.C. 1030); California adds Penal Code section 502. This note is not legal advice.

Safe places to practise: hardware and software you own, isolated from other people's networks; capture-the-flag events and deliberately vulnerable lab images; a course lab under the instructor's rules; a bug bounty, within its published policy.

Ownership is not the whole story: a shared dorm or campus network, a landlord's lock, a cloud provider's infrastructure or an employer's laptop belong to someone else, and radio transmission is regulated (in the US by the Federal Communications Commission).

Write this down before testing:

| Item | Example |
|---|---|
| Who authorised it | Name, role, date, in writing |
| In scope | These two dev boards, this VM, this subnet |
| Out of scope | Production services, other users' data |
| Allowed techniques | Fuzzing yes; denial of service no |
| Window and contact | Dates; who to call if something breaks |
| Data handling | What is stored, when deleted |

If you find a vulnerability in someone else's product: stop at the minimum proof, do not copy data, report privately through their security contact or published `security.txt` (RFC 9116), agree a disclosure timeline, and keep notes.

## Pitfalls

- Treating "it was publicly reachable" as permission.
- Scanning an address range that includes hosts outside the scope.
- A verbal "sure, go ahead" from someone without authority over the system.
- Publishing details before the owner can fix them.
- Testing a safety-relevant device (locks, vehicles, medical) while it is in real use.

## Related

- [[threat-modeling]]
- [[rfid-and-nfc-security-basics]]
- [[side-channel-attacks-overview]]
- [[network-troubleshooting-tools]]
- [[lab-notebook-template]]
