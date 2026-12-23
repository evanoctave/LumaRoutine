---
id: kb-uboot-overview
title: "U-Boot overview"
type: note
domain: linux
tags: [linux, embedded, bootloader, u-boot]
difficulty: 3
status: draft
prerequisites: [kb-linux-boot-process]
next: [kb-device-tree]
verified: false
updated: 2026-12-23
aliases: ["Das U-Boot"]
sources: [tb-6-09-embedded-linux-and-cross-compilation, tb-6-10-buildroot-and-yocto]
---

# U-Boot overview

U-Boot is the most widely used bootloader on embedded Linux boards. It initialises DRAM and boot devices, loads the kernel, device tree and optional initramfs into memory, sets the kernel command line and jumps to the kernel. It also has an interactive serial shell for bring-up and recovery.

Interrupt the countdown on the serial console to reach the prompt.

| Command | Purpose |
|---|---|
| `help`, `bdinfo` | commands available in this build; board information |
| `printenv`, `setenv`, `saveenv` | show, change, persist environment variables |
| `ls mmc 0:1` | list files on partition 1 of MMC device 0 |
| `load mmc 0:1 ${kernel_addr_r} Image` | read a file into RAM |
| `tftpboot ${kernel_addr_r} Image` | load over the network |
| `md`, `mw` | read and write memory |

A manual boot of a 64-bit ARM kernel (file names, partition and UART name are board-specific):

```text
setenv bootargs console=ttyS0,115200 root=/dev/mmcblk0p2 rootwait
load mmc 0:1 ${kernel_addr_r} Image
load mmc 0:1 ${fdt_addr_r} board.dtb
booti ${kernel_addr_r} - ${fdt_addr_r}
```

The `-` means no initramfs.

| Boot command | Image type |
|---|---|
| `booti` | arm64 `Image` (also RISC-V) |
| `bootz` | 32-bit ARM `zImage` |
| `bootm` | legacy `uImage` or FIT (Flattened Image Tree) |

The variable `bootcmd` runs automatically after `bootdelay` seconds. FIT images bundle kernel, device tree and initramfs with hashes and can be signed, which is the basis of U-Boot verified boot.

## Pitfalls

- Loading two files to overlapping addresses; the later one corrupts the earlier. Use the board's `*_addr_r` variables.
- `saveenv` with a broken `bootcmd`. Test with `run` before saving, and keep a recovery path.
- Device names differ between U-Boot (`mmc 0:1`) and Linux (`/dev/mmcblk0p1`), and Linux numbering can differ from U-Boot's.
- Leaving an unauthenticated console on a shipped product.
- Flashing a U-Boot built for a different board.

## Related

[[linux-boot-process]] · [[device-tree]] · [[root-filesystems-and-initramfs]] · [[bootloaders]] · [[secure-boot]] · [[firmware-update-strategies]] · [[uart]]
