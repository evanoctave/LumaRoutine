/* SPDX-License-Identifier: GPL-2.0 OR MIT */
#ifndef CHARDEV_LOGIC_H
#define CHARDEV_LOGIC_H

/*
 * Logic with no kernel dependency, so that tests/ can exercise it on the host
 * (with sanitizers) without loading anything. Move decisions here as the driver
 * grows: parsing, range checks, register value encoding, state machines.
 */

#define CHARDEV_SIZE_MIN 16u
#define CHARDEV_SIZE_DEFAULT 4096u
#define CHARDEV_SIZE_MAX 65536u

/**
 * chardev_clamp_size - turn a requested buffer size into a usable one
 * @requested: value given by the user; 0 means "use the default"
 *
 * Return: a size in [CHARDEV_SIZE_MIN, CHARDEV_SIZE_MAX].
 */
static inline unsigned int chardev_clamp_size(unsigned int requested)
{
	if (requested == 0)
		return CHARDEV_SIZE_DEFAULT;
	if (requested < CHARDEV_SIZE_MIN)
		return CHARDEV_SIZE_MIN;
	if (requested > CHARDEV_SIZE_MAX)
		return CHARDEV_SIZE_MAX;
	return requested;
}

#endif
