#include "blink.h"

#include <errno.h>
#include <stddef.h>

int blink_run(const struct board *board, unsigned count, unsigned half_period_ms) {
    if (board == NULL || board->led_set == NULL || board->delay_ms == NULL) {
        return -EINVAL;
    }
    for (unsigned i = 0; i < count; i++) {
        int err = board->led_set(board->ctx, true);
        if (err == 0) {
            board->delay_ms(board->ctx, half_period_ms);
            err = board->led_set(board->ctx, false);
        }
        if (err != 0) {
            (void)board->led_set(board->ctx, false);
            return err;
        }
        board->delay_ms(board->ctx, half_period_ms);
    }
    return 0;
}
