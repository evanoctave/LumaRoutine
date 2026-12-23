---
id: kb-ssh-hardening
title: "SSH hardening"
type: note
domain: security
tags: [security, linux, ssh, hardening]
difficulty: 2
status: draft
prerequisites: [kb-ssh-essentials]
next: [kb-firewall-basics, kb-linux-hardening-checklist]
verified: false
updated: 2026-12-23
aliases: [sshd hardening]
sources: [tb-6-18-security-fundamentals]
---

# SSH hardening

Secure Shell (SSH) hardening reduces who can attempt to log in and how: **keys only, no root login, named users, reachable only from where needed**. Set up and test a key first; see [[ssh-essentials]].

On the client:

```sh
ssh-keygen -t ed25519            # protect it with a passphrase
ssh-copy-id evan@example.com
```

On the server, for example `/etc/ssh/sshd_config.d/10-hardening.conf`:

```text
PubkeyAuthentication yes
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin no
AllowUsers evan
X11Forwarding no
```

Apply safely:

```sh
sudo sshd -t                                      # syntax check
sudo sshd -T | grep -Ei 'password|permitroot'     # effective values
sudo systemctl reload ssh                         # "sshd" on some distributions
```

Keep the current session open and prove a **new** login works before closing it.

For most options `sshd` uses the **first** value it reads. Ubuntu includes the drop-in directory at the top of `sshd_config`, and files are read in name order, so an earlier file (for instance one written by cloud-init) can override yours. `sshd -T` shows the truth.

Further steps: keep the server patched; do not expose it to the Internet if a virtual private network (VPN) will do; restrict source addresses in the [[firewall-basics|firewall]]; verify host key fingerprints on first connect; remove old lines from `authorized_keys`.

## Pitfalls

- Disabling passwords before confirming key login, on a headless machine.
- Treating a changed port as security; it only reduces log noise.
- Unencrypted private keys copied between machines. Make one key per machine.
- Forwarding your agent (`-A`) to a host you do not fully trust: its administrators can use your keys while connected.
- Ignoring the "host identification has changed" warning.

## Related

- [[ssh-essentials]]
- [[firewall-basics]]
- [[linux-hardening-checklist]]
- [[systemd-units]]
- [[project-homelab]]
