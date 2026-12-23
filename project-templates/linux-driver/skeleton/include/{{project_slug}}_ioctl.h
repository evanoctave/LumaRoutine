/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/* Interface shared by the module and user space. Once released, only add to it. */
#ifndef CHARDEV_IOCTL_H
#define CHARDEV_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

/* Fixed-width fields only, so 32-bit and 64-bit programs see the same layout. */
struct chardev_info {
	__u32 capacity;
	__u32 length;
};

/*
 * Pick your own magic number for a real driver and check it against
 * Documentation/userspace-api/ioctl/ioctl-number.rst in the kernel source.
 */
#define CHARDEV_IOC_MAGIC 0xB7
#define CHARDEV_IOC_GET_INFO _IOR(CHARDEV_IOC_MAGIC, 0, struct chardev_info)
#define CHARDEV_IOC_CLEAR _IO(CHARDEV_IOC_MAGIC, 1)

#endif
