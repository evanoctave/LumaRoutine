---
id: kb-least-privilege
title: "Least privilege"
type: note
domain: security
tags: [security, design, access-control]
difficulty: 2
status: draft
prerequisites: [kb-cia-triad]
next: [kb-linux-hardening-checklist]
verified: false
updated: 2026-12-23
aliases: [principle of least privilege, sandboxing]
sources: [tb-6-18-security-fundamentals, tb-6-15-systemd-and-service-management]
---

# Least privilege

Least privilege: every user, process, task and key gets **only the access its job needs, only while it needs it**. It limits what a compromise or a bug can damage.

| Level | Apply it by |
|---|---|
| Linux user | No daily root; specific `sudo` rules; one system user per service |
| Process | Drop privileges after setup; Linux capabilities instead of root ([[permissions-and-capabilities]]) |
| Service | systemd sandboxing directives ([[systemd-units]]) |
| Container | Non-root user, drop capabilities, avoid `--privileged` |
| Microcontroller | Unprivileged tasks and memory protection unit (MPU) regions; remove unused commands and peripherals |
| Credentials | Per-device, per-purpose, revocable, short-lived |

A service section that starts from very little:

```ini
[Service]
ExecStart=/usr/local/bin/sensor-logger
DynamicUser=yes
StateDirectory=sensor-logger
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
CapabilityBoundingSet=
SystemCallFilter=@system-service
```

`ProtectSystem=strict` makes the file system read-only for the service; `StateDirectory=` gives it a writable directory under `/var/lib`. `systemd-analyze security <unit>` lists what is still open (a heuristic score, not proof).

## Pitfalls

- `sudo` as the fix for "permission denied". Find the missing group, ownership or capability.
- Adding yourself to the `docker` group and thinking it is harmless: it is effectively root.
- One administrator token used by every script and device.
- Granting access temporarily and never removing it.
- Running a network-facing parser with the same privilege as the update or motor-control code.

## Related

- [[permissions-and-capabilities]]
- [[linux-hardening-checklist]]
- [[cgroups-and-namespaces]]
- [[privilege-levels]]
- [[defense-in-depth]]
