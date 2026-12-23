/** @file board_linux.h
 *  board.h on top of the Linux LED class in sysfs (/sys/class/leds/<name>/). */
#ifndef BOARD_LINUX_H
#define BOARD_LINUX_H

#include "board.h"

struct board_linux {
    char brightness_path[512];
    unsigned on_value; /**< max_brightness of the LED, or 1 when that file is absent */
};

/**
 * Fill @p board so that it drives the LED @p led_name under @p leds_dir.
 * @p self must live at least as long as @p board.
 * @return 0; -EINVAL for a name that is empty or not a single path component; -ENAMETOOLONG;
 *         or the negative errno from checking write access to the brightness file.
 */
int board_linux_init(struct board_linux *self, struct board *board, const char *leds_dir,
                     const char *led_name);

#endif
