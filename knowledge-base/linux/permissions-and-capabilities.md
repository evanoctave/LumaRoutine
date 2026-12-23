---
id: kb-permissions-and-capabilities
title: "Permissions and capabilities"
type: note
domain: linux
tags: [linux, permissions, capabilities, security]
difficulty: 2
status: draft
prerequisites: []
next: [kb-udev-rules]
verified: false
updated: 2026-12-23
aliases: [chmod, umask, setuid, capabilities]
sources: [tb-6-01-linux-fundamentals-and-internals, tb-6-18-security-fundamentals]
---

# Permissions and capabilities

Every process runs with a user ID and group IDs; every file has an owner, a group and **mode bits** granting read, write and execute to owner, group and others. **Capabilities** split the power of the root user into separate privileges that can be granted one at a time.

| Bit | Value | On a file | On a directory |
|---|---|---|---|
| r | 4 | read contents | list names |
| w | 2 | modify contents | create, delete, rename entries (needs x) |
| x | 1 | execute | traverse (reach entries by name) |

Special bits (leading octal digit): setuid `4` (run with the file owner's ID), setgid `2` (run with the file's group; on a directory, new files inherit the group), sticky `1` (on a directory such as `/tmp`, only the owner of an entry, the directory owner or root may delete it).

The kernel picks **one** class: owner if the user ID matches, else group, else others. New files get `requested_mode & ~umask`: with umask `022`, a request for `0666` yields `0644`.

```bash
chmod 640 config.ini            # rw- r-- ---
chmod u+x build.sh
sudo chown app:app /var/lib/app
id                              # your user and groups
sudo usermod -aG dialout "$USER"   # serial ports on Debian/Ubuntu; log in again
namei -l /path/to/file          # permissions of every path component
getcap ./server
sudo setcap cap_net_bind_service=+ep ./server
```

| Capability | Allows |
|---|---|
| `CAP_NET_BIND_SERVICE` | binding ports below 1024 |
| `CAP_NET_RAW` | raw and packet sockets |
| `CAP_SYS_NICE` | real-time priorities, affinity of other processes |
| `CAP_SYS_RAWIO` | low-level hardware and memory access |
| `CAP_DAC_OVERRIDE` | bypassing file permission checks |
| `CAP_SYS_ADMIN` | a very broad set; close to full root |

## Pitfalls

- `chmod -R 777` to silence an error, instead of fixing ownership or group membership.
- Expecting a new group to apply to already running shells.
- `usermod -G` without `-a`, which removes all other supplementary groups.
- Forgetting that deleting a file depends on the **directory's** permissions, not the file's.
- File capabilities vanish when the binary is rebuilt or copied without preserving attributes.
- Setting setuid on a script: Linux ignores it.

## Related

- [[udev-rules]]
- [[least-privilege]]
- [[linux-hardening-checklist]]
- [[cgroups-and-namespaces]]
- [[systemd-units]]
- [[linux-userspace-gpio-i2c-spi]]
