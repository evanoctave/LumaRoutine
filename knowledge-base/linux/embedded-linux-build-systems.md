---
id: kb-embedded-linux-build-systems
title: "Embedded Linux build systems"
type: note
domain: linux
tags: [linux, embedded, buildroot, yocto]
difficulty: 3
status: draft
prerequisites: [kb-cross-compilation, kb-linux-boot-process]
next: [kb-root-filesystems-and-initramfs]
verified: false
updated: 2026-12-23
aliases: ["Buildroot", "Yocto"]
sources: [tb-6-09-embedded-linux-and-cross-compilation, tb-6-10-buildroot-and-yocto]
---

# Embedded Linux build systems

An embedded Linux build system turns a configuration into a complete, reproducible image for a target board: cross-toolchain, bootloader, kernel, device trees and root filesystem. Buildroot and the Yocto Project are the two common choices.

| | Buildroot | Yocto Project |
|---|---|---|
| Configured by | Kconfig (`menuconfig`) | layers of recipes, built by BitBake |
| Output | root filesystem and boot images | a distribution, images, packages, SDK |
| On-target package manager | none | optional |
| Learning cost | low | high |
| Suits | small fixed-function devices, learning | product families, vendor board support packages |

A prebuilt distribution such as Raspberry Pi OS is a third option: fastest to start, larger, and harder to reproduce exactly.

Buildroot with the emulated 64-bit ARM board:

```sh
make qemu_aarch64_virt_defconfig
make menuconfig          # add packages
make                     # do not pass -j; set BR2_JLEVEL instead
ls output/images/
```

| Buildroot path | Meaning |
|---|---|
| `output/host/` | toolchain and host tools |
| `output/target/` | staging of the target root; not directly bootable |
| `output/images/` | what you flash or boot |

Customise without editing Buildroot itself: a *root filesystem overlay* directory is copied over the target, a post-build script adjusts it, and `BR2_EXTERNAL` holds your own packages and defconfigs. Save the configuration with `make savedefconfig`.

In Yocto a *recipe* (`.bb`) says how to fetch and build one component, a `.bbappend` modifies an existing recipe, a *layer* groups recipes (`meta-raspberrypi` supports Pi boards), and `bitbake core-image-minimal` builds a small image. The first build takes hours and needs tens of gigabytes.

## Pitfalls

- Expecting Buildroot to rebuild everything after a configuration change. Removed packages stay in `output/target/`; use `make clean`.
- Editing files under `output/` and losing them at the next clean build.
- Building on macOS directly; use a Linux virtual machine.
- Unpinned versions, so the image cannot be rebuilt later.
- Choosing Yocto for one hobby board and spending the time on the build system instead of the device.

## Related

[[cross-compilation]] · [[root-filesystems-and-initramfs]] · [[uboot-overview]] · [[device-tree]] · [[linux-boot-process]] · [[firmware-update-strategies]]
