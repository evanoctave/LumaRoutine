/** @file capture.h
 *  @brief Extending a 16-bit input capture with a software overflow count.
 */
#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdbool.h>
#include <stdint.h>

/** Build a 48-bit timestamp from a capture.
 *
 *  @param overflows    update events already counted by software
 *  @param ccr          captured counter value
 *  @param uif_pending  true if the update flag is set but not yet counted
 *
 *  When an overflow and a capture are both pending we do not know which came first. A small
 *  captured value means the counter had already wrapped; a large one means the capture happened
 *  just before the wrap. Valid if the ISR runs within half a counter period of the event.
 */
static inline uint64_t capture_extend(uint32_t overflows, uint16_t ccr, bool uif_pending)
{
    if (uif_pending && ccr < 0x8000u) {
        overflows++;
    }
    return ((uint64_t)overflows << 16) | ccr;
}

#endif /* CAPTURE_H */
