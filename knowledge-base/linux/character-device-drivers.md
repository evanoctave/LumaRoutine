---
id: kb-character-device-drivers
title: "Character device drivers"
type: note
domain: linux
tags: [linux, kernel, drivers]
difficulty: 4
status: draft
prerequisites: [kb-kernel-modules, kb-file-descriptors]
next: [kb-kernel-synchronization, kb-interrupt-handling-in-linux]
verified: false
updated: 2026-12-23
aliases: ["char driver", "cdev"]
sources: [tb-6-08-device-drivers]
---

# Character device drivers

A character device driver is kernel code behind a file in `/dev` that is used as a stream of bytes: a program calls `open`, `read`, `write`, `ioctl` and `close`, and the kernel routes each call to a function in the driver's `struct file_operations`. The device is identified by a major number (which driver) and a minor number (which instance).

The shortest route is a **miscellaneous device**, which registers the number and creates the `/dev` node in one call.

```c
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/module.h>

static const char msg[] = "hi\n";

static ssize_t demo_read(struct file *f, char __user *buf,
			 size_t len, loff_t *off)
{
	/* handles offset, short reads, EOF and copy_to_user */
	return simple_read_from_buffer(buf, len, off, msg, sizeof(msg) - 1);
}

static const struct file_operations demo_fops = {
	.owner = THIS_MODULE,
	.read = demo_read,
};

static struct miscdevice demo_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "demo",		/* appears as /dev/demo */
	.fops = &demo_fops,
	.mode = 0444,
};
module_misc_device(demo_dev);
MODULE_LICENSE("GPL");
```

The full route, needed for many minors or your own device class, is `alloc_chrdev_region`, `cdev_init`, `cdev_add`, `class_create` and `device_create`, each undone in reverse order on failure and on exit. `class_create` lost its module argument in Linux 6.4.

| `read` returns | Meaning to the caller |
|---|---|
| `> 0` | that many bytes; may be fewer than asked |
| `0` | end of file |
| `-EAGAIN` | non-blocking descriptor and no data yet |
| `-ERESTARTSYS` | a signal interrupted a wait |
| `-EFAULT` | bad user buffer |

## Pitfalls

- `copy_to_user` returns the number of bytes **not** copied, not an error code. Return `-EFAULT` if it is non-zero.
- Ignoring `*off`, so `cat` receives the same data forever.
- Several processes can call the driver at once. Protect shared state.
- `ioctl` numbers chosen by hand: build them with `_IO`, `_IOR`, `_IOW` and keep structure layouts identical for 32-bit and 64-bit callers.
- Writing a new driver when a subsystem already fits (Industrial I/O, input, hardware monitoring).

## Related

[[kernel-modules]] · [[file-descriptors]] · [[virtual-filesystem-and-devfs]] · [[udev-rules]] · [[kernel-synchronization]] · [[interrupt-handling-in-linux]]
