---
id: kb-kernel-vs-user-space
title: "Kernel space vs user space"
type: note
domain: linux
tags: [linux, kernel, privilege]
difficulty: 2
status: draft
prerequisites: [kb-privilege-levels, kb-virtual-memory]
next: [kb-kernel-modules, kb-system-calls]
verified: false
updated: 2026-12-23
aliases: ["user mode", "kernel mode"]
sources: [tb-6-01-linux-fundamentals-and-internals, tb-6-06-system-calls]
---

# Kernel space vs user space

Kernel space is code that runs with full CPU privilege and can reach all hardware and memory. User space is everything else: unprivileged processes, each in its own virtual address space, which must ask the kernel to act for them through [[system-calls]].

| | User space | Kernel space |
|---|---|---|
| CPU level | arm64 EL0, x86 ring 3 | arm64 EL1, x86 ring 0 |
| A bad pointer | that process gets `SIGSEGV` | an "oops" or panic; state may be corrupt |
| Library | full C library | no libc; kernel APIs such as `printk`, `kmalloc` |
| Stack | large, grows on demand | small and fixed (commonly 8 or 16 KiB) |
| Floating point | free to use | avoided; needs explicit architecture-specific guards |

The boundary is crossed by a system call, by an exception (page fault, illegal instruction) or by a hardware interrupt. A crossing costs far more than a function call, which is why `stdio` buffers data before calling `write`.

The kernel never trusts a user pointer. It copies data with `copy_from_user` and `copy_to_user`, which check the range and handle faults.

```text
process:  read(fd, buf, n)
            | trap (svc on arm64, syscall on x86-64)
kernel:   VFS -> driver .read() -> copy_to_user(buf, ...)
            | return
process:  return value, or -1 with errno set
```

Inside the kernel, errors are negative numbers such as `-EINVAL`; the C library turns them into `-1` plus `errno`.

Where should a driver live? Prefer user space when the kernel already exposes the bus (`i2c-dev`, `spidev`, GPIO character device, `libusb`): a crash kills one process and debugging uses [[gdb-essentials|GDB]]. Choose the kernel when you must handle interrupts with low latency, share the device safely among programs, or plug into an existing subsystem such as networking or Industrial I/O.

## Pitfalls

- Dereferencing a user pointer directly in a driver.
- Large arrays on the kernel stack. Allocate them instead.
- Sleeping while holding a spinlock or inside an interrupt handler.
- Assuming running as root puts your program in kernel space. It does not; root is a user-space identity with more permissions.

## Related

[[system-calls]] · [[privilege-levels]] · [[virtual-memory]] · [[kernel-modules]] · [[linux-userspace-gpio-i2c-spi]] · [[processes-and-threads]] · [[errno-and-error-returns]]
