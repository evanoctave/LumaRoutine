---
id: kb-ssh-essentials
title: "SSH essentials"
type: note
domain: linux
tags: [linux, ssh, remote, keys]
difficulty: 1
status: draft
prerequisites: [kb-shell-essentials]
next: [kb-ssh-hardening]
verified: false
updated: 2026-12-23
aliases: [Secure Shell, ssh config, port forwarding]
sources: [tb-6-01-linux-fundamentals-and-internals, tb-6-18-security-fundamentals]
---

# SSH essentials

**SSH** (Secure Shell) gives an encrypted, authenticated connection for remote shells, file copies and port forwarding. The server proves its identity with a **host key** (remembered in `~/.ssh/known_hosts`); you prove yours with a **key pair**, whose private half never leaves your machine.

```bash
ssh-keygen -t ed25519 -C "laptop"          # set a passphrase
ssh-copy-id evan@example.com               # install the public key
ssh evan@example.com 'uname -a'            # run one command
rsync -av --dry-run build/ pi:app/         # preview, then drop --dry-run
scp firmware.bin pi:/tmp/
ssh -v pi                                  # debug a failing login
```

Put repeated settings in `~/.ssh/config`:

```text
Host pi
    HostName pi.example.com
    User evan
    IdentityFile ~/.ssh/id_ed25519

Host board
    HostName board.internal.example.com
    ProxyJump pi
```

| Forwarding | Command | Effect |
|---|---|---|
| Local | `ssh -L 8080:localhost:80 pi` | your port 8080 reaches port 80 as seen from `pi` |
| Remote | `ssh -R 9000:localhost:3000 pi` | port 9000 on `pi` reaches your port 3000 |
| Dynamic | `ssh -D 1080 pi` | local SOCKS proxy through `pi` |
| Jump | `ssh -J pi evan@board` | connect through an intermediate host |

`localhost` in `-L` is resolved on the **server** side.

The server rejects keys if permissions are loose: keep `~/.ssh` at `700` and private keys and `authorized_keys` at `600`. Long jobs should run under `tmux` or a service so they survive a dropped connection.

## Pitfalls

- Ignoring "REMOTE HOST IDENTIFICATION HAS CHANGED". Confirm why (reinstall, new board) before removing the old entry with `ssh-keygen -R host`.
- Copying the private key to servers. Use `ProxyJump` instead.
- Enabling agent forwarding to untrusted hosts: root there can use your loaded keys while you are connected.
- Changing `sshd` configuration and closing your only session before testing a new login.
- Getting the direction of `-L` and `-R` backwards.

## Related

- [[shell-essentials]]
- [[ssh-hardening]]
- [[permissions-and-capabilities]]
- [[symmetric-vs-asymmetric-crypto]]
- [[network-troubleshooting-tools]]
- [[remote-debugging-with-gdb]]
- [[sheet-vim-and-tmux]]
