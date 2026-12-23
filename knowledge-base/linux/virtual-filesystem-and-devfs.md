---
id: kb-virtual-filesystem-and-devfs
title: "Virtual filesystem and /dev"
type: note
domain: linux
tags: [linux, kernel, filesystem]
difficulty: 3
status: draft
prerequisites: [kb-file-descriptors]
next: [kb-character-device-drivers]
verified: false
updated: 2026-12-23
aliases: ["VFS", "devtmpfs", "devfs"]
sources: [tb-6-05-filesystems-and-io]
---

# Virtual filesystem and /dev

The virtual filesystem (VFS) is the kernel layer that gives every filesystem and device the same file interface, so `read` works on an ext4 file, a socket, a `/proc` entry or a serial port. Device files live in `/dev`, which today is a `devtmpfs` populated by the kernel and adjusted by [[udev-rules|udev]]. The older `devfs` was removed from Linux; the name survives loosely.

| VFS object | Represents |
|---|---|
| superblock | one mounted filesystem |
| inode | one file: type, permissions, size, data location; not its name |
| dentry | one path component: a name pointing to an inode |
| file | one `open`: current offset and flags |

```text
fd (per process) -> struct file -> dentry -> inode -> operations (ext4, procfs, driver ...)
```

Descriptors duplicated by `dup` or inherited through `fork` share one `struct file`, hence one offset. Two separate `open` calls get two.

A device node holds only a type (character or block) and a `major:minor` pair:

```text
$ ls -l /dev/null
crw-rw-rw- 1 root root 1, 3 ... /dev/null
```

`c` is character, `b` is block (random access through the page cache, such as a disk). `mknod /tmp/x c 1 3` would create another node for the same null device, which needs root.

| Filesystem type | Where | Backing |
|---|---|---|
| ext4, f2fs, squashfs | disks, flash cards | storage |
| tmpfs | `/tmp` on some systems, `/run` | RAM and swap |
| devtmpfs | `/dev` | kernel device model |
| proc, sysfs | `/proc`, `/sys` | generated on demand |

`mount` or `findmnt` shows what is mounted where.

## Pitfalls

- Deleting a file that a process still holds open frees no space until it is closed (`lsof +L1` finds these).
- A rename is atomic only within one filesystem; across filesystems `rename` fails with `EXDEV`.
- A successful `write` usually means data reached the page cache, not the medium. Use `fsync` when it matters.
- Hand-made nodes in `/dev` vanish at reboot.
- Writing to the wrong block device in `/dev` destroys it without any prompt; check with `lsblk` first.

## Related

[[file-descriptors]] · [[character-device-drivers]] · [[sysfs-and-procfs]] · [[udev-rules]] · [[shared-memory-and-mmap]] · [[root-filesystems-and-initramfs]]
