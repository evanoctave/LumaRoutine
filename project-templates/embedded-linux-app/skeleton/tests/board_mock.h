/** @file board_mock.h
 *  A board that records what the application asked for instead of doing it. */
#ifndef BOARD_MOCK_H
#define BOARD_MOCK_H

#include "board.h"

#include <stddef.h>

struct board_mock {
    char log[64];         /**< '1' LED on, '0' LED off, 'd' delay; NUL terminated */
    size_t length;
    unsigned delayed_ms;  /**< sum of all delays; nothing actually sleeps */
    unsigned set_calls;
    unsigned fail_on_set; /**< this led_set call (1 = first) returns -EIO; 0 = never */
};

/** Reset @p mock and return a board backed by it. */
struct board board_mock_init(struct board_mock *mock);

#endif
