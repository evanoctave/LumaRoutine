---
id: kb-sysfs-and-procfs
title: "sysfs and procfs"
type: note
domain: linux
tags: [linux, kernel, filesystem]
difficulty: 2
status: draft
prerequisites: [kb-kernel-vs-user-space]
next: [kb-virtual-filesystem-and-devfs]
verified: false
updated: 2026-12-23
aliases: ["/proc", "/sys"]
sources: [tb-6-05-filesystems-and-io, tb-6-08-device-drivers]
---

# sysfs and procfs

procfs (mounted at `/proc`) and sysfs (mounted at `/sys`) are filesystems with no storage behind them: the kernel generates file contents when you read and acts when you write. procfs is mainly about processes and general kernel state; sysfs mirrors the kernel's model of devices, drivers and buses, ideally with one value per file.

| Path | Content |
|---|---|
| `/proc/<pid>/maps` | memory mappings of a process |
| `/proc/<pid>/status`, `/proc/<pid>/fd/` | state and open descriptors |
| `/proc/meminfo`, `/proc/cpuinfo` | memory and CPU summary |
| `/proc/interrupts` | interrupt counts per CPU |
| `/proc/cmdline` | kernel command line |
| `/proc/sys/` | tunables, also reachable with `sysctl` |
| `/sys/class/<class>/` | devices grouped by function |
| `/sys/bus/<bus>/devices/`, `.../drivers/` | what exists and what is bound |
| `/sys/devices/` | the real device hierarchy |
| `/sys/module/<name>/parameters/` | module parameters |

A driver adds a read-only sysfs attribute like this:

```c
#include <linux/device.h>
#include <linux/sysfs.h>

static ssize_t answer_show(struct device *dev,
			   struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", 42);
}
static DEVICE_ATTR_RO(answer);	/* defines dev_attr_answer */

static struct attribute *demo_attrs[] = { &dev_attr_answer.attr, NULL };
ATTRIBUTE_GROUPS(demo);		/* defines demo_groups */
```

Attach `demo_groups` through the driver's or class's `dev_groups` so that the files exist before user space is told about the device.

## Pitfalls

- `stat` often reports size 0 (procfs) or one page (sysfs); read until end of file instead of trusting the size.
- Content can change between two reads, and a process can exit while you walk `/proc/<pid>`. Treat errors as normal.
- `echo` appends a newline; a driver's store function must accept it.
- `sudo echo 1 > /sys/...` fails because your shell, not `sudo`, opens the file. Use `echo 1 | sudo tee /sys/...`.
- Creating new `/proc` entries for device data. Use sysfs, or debugfs for debugging output.

## Related

[[virtual-filesystem-and-devfs]] · [[udev-rules]] · [[character-device-drivers]] · [[kernel-modules]] · [[cgroups-and-namespaces]] · [[processes-and-threads]]
