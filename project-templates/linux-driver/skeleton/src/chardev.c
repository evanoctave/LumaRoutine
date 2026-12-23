// SPDX-License-Identifier: GPL-2.0 OR MIT
/*
 * {{project_slug}}: skeleton of a misc character device.
 *
 * One global buffer behind /dev/{{project_slug}}. Replace the buffer with your
 * hardware; keep the error handling, the locking and the __user copies.
 */
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#include "chardev_logic.h"
#include "{{project_slug}}_ioctl.h"

static unsigned int buffer_size = CHARDEV_SIZE_DEFAULT;
module_param(buffer_size, uint, 0444);
MODULE_PARM_DESC(buffer_size, "Buffer size in bytes (0 = default, clamped to 16..65536)");

/* chardev_lock protects the buffer contents and chardev_len. */
static DEFINE_MUTEX(chardev_lock);
static char *chardev_buf;
static size_t chardev_len;

static int chardev_open(struct inode *inode, struct file *file)
{
	/* Stub: allocate per-open state here and free it in .release. */
	pr_debug("open\n");
	return 0;
}

static ssize_t chardev_read(struct file *file, char __user *ubuf, size_t count,
			    loff_t *ppos)
{
	ssize_t ret;

	if (mutex_lock_interruptible(&chardev_lock))
		return -ERESTARTSYS;
	ret = simple_read_from_buffer(ubuf, count, ppos, chardev_buf,
				      chardev_len);
	mutex_unlock(&chardev_lock);
	return ret;
}

static ssize_t chardev_write(struct file *file, const char __user *ubuf,
			     size_t count, loff_t *ppos)
{
	ssize_t ret;

	if (mutex_lock_interruptible(&chardev_lock))
		return -ERESTARTSYS;
	/* Returning 0 for a full buffer would make callers retry forever. */
	if (count && *ppos >= buffer_size) {
		ret = -ENOSPC;
	} else {
		ret = simple_write_to_buffer(chardev_buf, buffer_size, ppos,
					     ubuf, count);
		if (ret > 0 && *ppos > chardev_len)
			chardev_len = *ppos;
	}
	mutex_unlock(&chardev_lock);
	return ret;
}

static long chardev_ioctl(struct file *file, unsigned int cmd,
			  unsigned long arg)
{
	struct chardev_info info = { .capacity = buffer_size };

	switch (cmd) {
	case CHARDEV_IOC_GET_INFO:
		if (mutex_lock_interruptible(&chardev_lock))
			return -ERESTARTSYS;
		info.length = chardev_len;
		mutex_unlock(&chardev_lock);
		if (copy_to_user((void __user *)arg, &info, sizeof(info)))
			return -EFAULT;
		return 0;
	case CHARDEV_IOC_CLEAR:
		if (!(file->f_mode & FMODE_WRITE))
			return -EBADF;
		if (mutex_lock_interruptible(&chardev_lock))
			return -ERESTARTSYS;
		memset(chardev_buf, 0, buffer_size);
		chardev_len = 0;
		mutex_unlock(&chardev_lock);
		return 0;
	default:
		return -ENOTTY;
	}
}

static const struct file_operations chardev_fops = {
	.owner = THIS_MODULE,
	.open = chardev_open,
	.read = chardev_read,
	.write = chardev_write,
	.unlocked_ioctl = chardev_ioctl,
	/* The argument is a pointer and the struct has the same layout in 32 bit. */
	.compat_ioctl = compat_ptr_ioctl,
	.llseek = default_llseek,
};

static struct miscdevice chardev_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "{{project_slug}}",
	.fops = &chardev_fops,
	.mode = 0600,
};

static int __init chardev_init(void)
{
	int ret;

	buffer_size = chardev_clamp_size(buffer_size);
	chardev_buf = kzalloc(buffer_size, GFP_KERNEL);
	if (!chardev_buf)
		return -ENOMEM;

	/* Register last: the device is usable as soon as this returns. */
	ret = misc_register(&chardev_misc);
	if (ret) {
		pr_err("misc_register failed: %d\n", ret);
		kfree(chardev_buf);
		return ret;
	}
	pr_info("loaded, buffer_size=%u\n", buffer_size);
	return 0;
}

static void __exit chardev_exit(void)
{
	misc_deregister(&chardev_misc);
	kfree(chardev_buf);
	pr_info("unloaded\n");
}

module_init(chardev_init);
module_exit(chardev_exit);

MODULE_AUTHOR("{{author}}");
MODULE_DESCRIPTION("{{project_slug}} misc character device");
MODULE_LICENSE("Dual MIT/GPL");
MODULE_VERSION("0.1.0");
