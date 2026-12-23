---
id: kb-linux-hardening-checklist
title: "Linux hardening checklist"
type: note
domain: security
tags: [security, linux, checklist, server]
difficulty: 2
status: draft
prerequisites: [kb-least-privilege, kb-ssh-hardening, kb-firewall-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [server hardening]
sources: [tb-6-18-security-fundamentals, tb-6-15-systemd-and-service-management]
---

# Linux hardening checklist

A baseline for a small Ubuntu or Debian server or a Raspberry Pi: reduce what is exposed, keep it patched, and be able to notice and recover. Run it at install and again every few months.

| Check | How |
|---|---|
| [ ] Supported release, updates applied | `sudo apt update && sudo apt upgrade` |
| [ ] Automatic security updates | `unattended-upgrades` package |
| [ ] Know every listening port | `sudo ss -tulpn` |
| [ ] Unneeded services off | `systemctl list-units --type=service --state=running`; `sudo systemctl disable --now NAME` |
| [ ] Default-deny inbound firewall | [[firewall-basics]] |
| [ ] SSH keys only, no root login | [[ssh-hardening]] |
| [ ] No default or shared accounts | `getent passwd`; lock with `sudo usermod -L NAME` (does not block SSH keys) |
| [ ] Short sudo and docker group lists | `getent group sudo docker` |
| [ ] Secrets not world-readable | `chmod 600`; never in git |
| [ ] Unexpected set-user-ID programs | `sudo find / -xdev -perm -4000 -type f` |
| [ ] Services sandboxed, non-root | [[least-privilege]] |
| [ ] Logs reviewed | `journalctl -p warning -b` |
| [ ] Backups exist and a restore was tried | Copy kept off the machine |
| [ ] Disk encryption where theft matters | Chosen at install (LUKS) |

For containers: pinned and updated images, non-root user, no mounted Docker socket unless the container is meant to control the host.

Record the intended state (ports, users, services) in a text file in version control, so that drift is visible.

## Pitfalls

- Hardening once and never patching.
- Copying a long hardening script you do not understand, then being unable to debug the machine.
- Exposing a dashboard or database "temporarily".
- Backups on the same disk, or writable by the account that could be compromised.
- Enabling a firewall or SSH change remotely with no console fallback.

## Related

- [[ssh-hardening]]
- [[firewall-basics]]
- [[least-privilege]]
- [[systemd-units]]
- [[permissions-and-capabilities]]
- [[sheet-linux-commands]]
- [[project-homelab]]
