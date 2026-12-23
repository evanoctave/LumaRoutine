/** @file board.h
 *  The only hardware operations the application needs. The real implementation is in
 *  board_linux.c; tests use tests/board_mock.c. A new peripheral gets a new function here. */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>

struct board {
    /** Switch the LED on or off. Returns 0, or a negative errno value. */
    int (*led_set)(void *ctx, bool on);
    /** Wait for at least @p ms milliseconds. */
    void (*delay_ms)(void *ctx, unsigned ms);
    /** Passed unchanged to every call. */
    void *ctx;
};

#endif
