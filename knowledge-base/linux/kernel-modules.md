---
id: kb-kernel-modules
title: "Kernel modules"
type: note
domain: linux
tags: [linux, kernel, modules]
difficulty: 3
status: draft
prerequisites: [kb-kernel-vs-user-space]
next: [kb-character-device-drivers]
verified: false
updated: 2026-12-23
aliases: ["LKM", "loadable kernel module", "ko"]
sources: [tb-6-07-kernel-modules]
---

# Kernel modules

A loadable kernel module (LKM) is an object file (`.ko`) that is linked into the running kernel on demand, so a driver can be added or removed without rebooting. It runs with full kernel privilege: a bug in it is a kernel bug.

`hello.c`:

```c
#include <linux/init.h>
#include <linux/module.h>
#include <linux/moduleparam.h>

static int count = 1;
module_param(count, int, 0444);
MODULE_PARM_DESC(count, "number of greetings");

static int __init hello_init(void)
{
	for (int i = 0; i < count; i++)
		pr_info("hello: loaded\n");
	return 0;	/* a negative errno aborts the load */
}

static void __exit hello_exit(void)
{
	pr_info("hello: unloaded\n");
}

module_init(hello_init);
module_exit(hello_exit);
MODULE_LICENSE("GPL");
```

`Makefile` (recipe lines start with a tab):

```make
obj-m := hello.o
KDIR ?= /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
```

| Command | Effect |
|---|---|
| `sudo insmod hello.ko count=3` | load one file, no dependency handling |
| `sudo modprobe name` | load an installed module and its dependencies |
| `sudo rmmod hello` | unload |
| `lsmod`, `modinfo hello.ko` | list loaded; show metadata |
| `dmesg` | read the module's messages |

To cross-compile, point `KDIR` at the configured target kernel tree and pass `ARCH=` and `CROSS_COMPILE=` (see [[cross-compilation]]).

## Pitfalls

- Building against headers that do not match the running kernel: the load fails with a version magic mismatch.
- The in-kernel API is not stable. Code from an old tutorial often fails to compile on a current kernel.
- Init that fails half-way without undoing earlier steps leaks resources until reboot. Unwind in reverse order.
- With Secure Boot or enforced module signatures, unsigned modules are rejected.
- A non-GPL licence string blocks access to GPL-only symbols and taints the kernel.
- Experimenting on a machine you care about. Use a virtual machine or a spare board.

## Related

[[kernel-vs-user-space]] · [[character-device-drivers]] · [[udev-rules]] · [[sysfs-and-procfs]] · [[make-essentials]] · [[cross-compilation]] · [[secure-boot]]
