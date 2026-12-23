#include "heartbeat.h"

void heartbeat_init(heartbeat_t *hb, uint32_t period_ms, uint32_t now_ms) {
    hb->period_ms = period_ms;
    hb->last_ms = now_ms;
    hb->led_on = false;
}

bool heartbeat_poll(heartbeat_t *hb, uint32_t now_ms) {
    /* Unsigned subtraction gives the elapsed time even after the counter wraps. */
    if (now_ms - hb->last_ms < hb->period_ms) {
        return false;
    }
    hb->last_ms = now_ms;
    hb->led_on = !hb->led_on;
    return true;
}
