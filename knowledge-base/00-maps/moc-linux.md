---
id: kb-moc-linux
title: "Map of content: Linux"
type: moc
domain: linux
tags: [linux, embedded-linux, moc]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [Linux map]
sources: [tb-6-01-linux-fundamentals-and-internals, tb-6-02-processes-and-threads, tb-6-06-system-calls, tb-6-09-embedded-linux-and-cross-compilation]
---

# Map of content: Linux

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `linux/` directory.

## Daily use

- [[shell-essentials]]: open this when writing or debugging a shell command or script.
- [[ssh-essentials]]: open this when logging in to a server or board, copying files or forwarding a port.
- [[permissions-and-capabilities]]: open this when you get "Permission denied".
- [[systemd-units]]: open this when a program must start at boot and restart on failure.

## Kernel interface and processes

- [[system-calls]]: open this when you need to know how user code enters the kernel or how errors return.
- [[file-descriptors]]: open this when redirecting, duplicating or leaking open files.
- [[processes-and-threads]]: open this when using `fork`, `exec` or `wait`, or choosing between processes and threads.
- [[signals]]: open this when handling Ctrl-C or `SIGTERM`, or a process dies unexpectedly.
- [[linux-scheduling]]: open this when setting priorities, affinity or real-time policy.

## Communication and concurrency

- [[pipes-and-ipc]]: open this when two processes must exchange data.
- [[shared-memory-and-mmap]]: open this when mapping a file or sharing bulk data.
- [[posix-threads]]: open this when creating threads or using mutexes and condition variables.
- [[epoll-and-io-multiplexing]]: open this when one thread must serve many descriptors.

## Isolation and investigation

- [[cgroups-and-namespaces]]: open this when limiting resources or explaining what a container is.
- [[strace-and-ltrace]]: open this when a program fails or hangs with no useful message.

## Kernel and drivers

- [[kernel-vs-user-space]]: open this when deciding which side of the boundary code belongs on.
- [[virtual-filesystem-and-devfs]]: open this when asking how `/dev` entries map to drivers.
- [[sysfs-and-procfs]]: open this when reading or changing kernel state from files.
- [[kernel-modules]]: open this when building, loading or inspecting a module.
- [[character-device-drivers]]: open this when exposing a device through `read`, `write` and `ioctl`.
- [[interrupt-handling-in-linux]]: open this when a driver must respond to a hardware interrupt.
- [[kernel-synchronization]]: open this when choosing a lock in kernel code.
- [[udev-rules]]: open this when a device needs a stable name or non-root access.

## Embedded Linux

- [[linux-boot-process]]: open this when a board stops somewhere between power-on and login.
- [[uboot-overview]]: open this when working at the bootloader prompt.
- [[device-tree]]: open this when describing hardware to the kernel.
- [[root-filesystems-and-initramfs]]: open this when building or repairing what the kernel mounts first.
- [[embedded-linux-build-systems]]: open this when choosing between Buildroot, Yocto and a stock distribution.
- [[linux-userspace-gpio-i2c-spi]]: open this when driving pins or buses without writing a driver.

## Suggested reading order

1. Use the machine: [[shell-essentials]], [[ssh-essentials]], [[permissions-and-capabilities]].
2. Understand programs: [[system-calls]], [[file-descriptors]], [[processes-and-threads]], [[signals]].
3. Combine them: [[pipes-and-ipc]], [[shared-memory-and-mmap]], [[posix-threads]], [[epoll-and-io-multiplexing]].
4. Operate them: [[systemd-units]], [[linux-scheduling]], [[cgroups-and-namespaces]], [[strace-and-ltrace]].
5. Go below: [[kernel-vs-user-space]], [[virtual-filesystem-and-devfs]], [[sysfs-and-procfs]], [[udev-rules]], [[kernel-modules]], [[character-device-drivers]], [[interrupt-handling-in-linux]], [[kernel-synchronization]].
6. Build an image: [[linux-boot-process]], [[uboot-overview]], [[device-tree]], [[root-filesystems-and-initramfs]], [[embedded-linux-build-systems]], [[linux-userspace-gpio-i2c-spi]].

## Textbook chapters

`tb-6-01-linux-fundamentals-and-internals`, `tb-6-02-processes-and-threads`, `tb-6-03-scheduling`, `tb-6-04-virtual-memory`, `tb-6-05-filesystems-and-io`, `tb-6-06-system-calls`, `tb-6-07-kernel-modules`, `tb-6-08-device-drivers`, `tb-6-09-embedded-linux-and-cross-compilation`, `tb-6-10-buildroot-and-yocto`, `tb-6-12-socket-programming`, `tb-6-15-systemd-and-service-management`, `tb-6-16-docker-and-containers`.

## Sheets, procedures and snippets

- Sheets: [[sheet-linux-commands]], [[sheet-vim-and-tmux]], [[sheet-regex]], [[sheet-gdb-commands]].
- Procedures: [[procedure-debug-segfault]], [[procedure-find-memory-leak]], [[procedure-find-data-race]], [[procedure-debug-network-connectivity]].
- Snippets: [[snippet-posix-signal-handler]], [[snippet-pthread-mutex-condvar]], [[snippet-tcp-echo-client]], [[snippet-udp-send-receive]].
- Glossary: [[glossary-linux-and-operating-systems]].
