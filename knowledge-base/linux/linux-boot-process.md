---
id: kb-linux-boot-process
title: "Linux boot process"
type: note
domain: linux
tags: [linux, boot, embedded]
difficulty: 2
status: draft
prerequisites: [kb-kernel-vs-user-space]
next: [kb-uboot-overview, kb-root-filesystems-and-initramfs]
verified: false
updated: 2026-12-23
aliases: ["boot sequence"]
sources: [tb-6-01-linux-fundamentals-and-internals, tb-6-09-embedded-linux-and-cross-compilation]
---

# Linux boot process

The Linux boot process is a chain of loaders. Each stage sets up just enough hardware to find and start the next one, until the kernel mounts a root filesystem and starts the first user-space program, process ID (PID) 1.

```text
power-on
  -> boot ROM (in the SoC, fixed)            picks a boot device from straps/fuses
  -> first-stage loader (e.g. U-Boot SPL)    initialises DRAM
  -> bootloader (U-Boot, GRUB, ...)          loads kernel, device tree, initramfs
  -> kernel                                  memory, scheduler, drivers
  -> /init in initramfs (optional)           finds and mounts the real root
  -> /sbin/init as PID 1 (systemd, BusyBox)  starts services
```

SoC means system on chip; SPL is the U-Boot Secondary Program Loader, small enough to run from on-chip RAM before DRAM works.

The chain differs by platform. A PC uses UEFI (Unified Extensible Firmware Interface) firmware instead of the first stages. A Raspberry Pi Zero 2 W starts on its VideoCore GPU, which loads firmware files from the boot partition and then the ARM kernel; U-Boot is optional there. Many 64-bit ARM systems also run Trusted Firmware-A before the bootloader.

| Handed to the kernel | Carries |
|---|---|
| Kernel command line | `console=`, `root=`, `rootwait`, `init=` |
| Device tree blob (DTB) | description of non-discoverable hardware |
| Initramfs | early user space in RAM |

| Question | Where to look on a running system |
|---|---|
| What command line was used? | `cat /proc/cmdline` |
| What did the kernel print? | `dmesg` (may need root) |
| Where did boot time go? (systemd) | `systemd-analyze blame` |

The last message on the serial console tells you which stage failed: nothing at all points at power, boot media or the first stage; a loader prompt but no kernel output points at load addresses or `console=`; `Unable to mount root fs` points at `root=`, a missing storage or filesystem driver, or a missing `rootwait`.

## Pitfalls

- Wrong `console=` device or baud rate: the kernel boots but looks dead.
- Driver for the root device built as a module with no initramfs to load it from.
- Omitting `rootwait` when the root is on a card or USB device that appears late.
- Assuming every board uses U-Boot.

## Related

[[uboot-overview]] · [[device-tree]] · [[root-filesystems-and-initramfs]] · [[embedded-linux-build-systems]] · [[systemd-units]] · [[bootloaders]] · [[secure-boot]] · [[uart]]
