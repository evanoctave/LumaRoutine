---
id: kb-root-filesystems-and-initramfs
title: "Root filesystems and initramfs"
type: note
domain: linux
tags: [linux, embedded, boot, filesystem]
difficulty: 3
status: draft
prerequisites: [kb-linux-boot-process]
next: [kb-embedded-linux-build-systems]
verified: false
updated: 2026-12-23
aliases: ["initrd", "rootfs"]
sources: [tb-6-09-embedded-linux-and-cross-compilation, tb-6-10-buildroot-and-yocto]
---

# Root filesystems and initramfs

The root filesystem is the tree mounted at `/`: it holds init, libraries, programs and configuration. An **initramfs** is a small root filesystem, packed as a `cpio` archive (often compressed), that the kernel unpacks into RAM and uses first, typically to load drivers or unlock storage before switching to the real root. Some embedded systems never switch and run entirely from it.

| Minimum content | Why |
|---|---|
| `/init` (initramfs) or `/sbin/init` | first program, process ID 1 |
| a shell and utilities, often BusyBox | scripts and recovery |
| the dynamic loader and libraries, unless statically linked | programs must start |
| `/dev`, `/proc`, `/sys` directories | mount points |

A minimal `/init` script (the file must be executable):

```sh
#!/bin/sh
mount -t devtmpfs devtmpfs /dev
mount -t proc proc /proc
mount -t sysfs sysfs /sys
exec sh
```

Pack it from inside the staging directory:

```sh
find . | cpio -o -H newc | gzip > ../initramfs.cpio.gz
```

To move to a real root, mount it and `exec switch_root /mnt /sbin/init`.

| Format | Writable | Typical use |
|---|---|---|
| ext4 | yes | SD card, eMMC (embedded MultiMediaCard) |
| squashfs | no, compressed | read-only system image |
| UBIFS | yes | raw NAND or NOR flash through UBI |
| initramfs, tmpfs | RAM only | rescue, stateless devices |

A robust device layout is a read-only root with a separate writable data partition, or two root slots for updates with rollback.

## Pitfalls

- `Kernel panic - not syncing: VFS: Unable to mount root fs`: wrong `root=`, or the driver is missing.
- `init` reported "not found" although the file exists: wrong interpreter line, missing dynamic loader, wrong architecture or Windows line endings.
- PID 1 exiting causes a kernel panic. End scripts with `exec`.
- Packing the archive with a leading directory, so `/init` lands in a subfolder.
- Constant logging to a writable root on an SD card, wearing it out and risking corruption at power loss.

## Related

[[linux-boot-process]] · [[uboot-overview]] · [[embedded-linux-build-systems]] · [[virtual-filesystem-and-devfs]] · [[static-vs-dynamic-linking]] · [[flash-memory-and-wear]] · [[firmware-update-strategies]]
