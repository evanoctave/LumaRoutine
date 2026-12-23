#include "sequence.h"

uint32_t sequence_update(struct sequence_tracker *tracker, uint32_t received) {
    /* Unsigned subtraction is modular, which makes the wrap case need no special code. */
    const uint32_t missed = tracker->started ? received - tracker->next : 0U;

    tracker->next = received + 1U;
    tracker->started = true;
    return missed;
}
