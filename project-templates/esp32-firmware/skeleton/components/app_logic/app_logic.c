#include "app_logic.h"

#include <stddef.h>

bool heartbeat_init(heartbeat_t *hb, uint32_t now_ms, uint32_t period_ms, uint32_t on_ms) {
    if (hb == NULL || period_ms == 0 || on_ms > period_ms) {
        return false;
    }
    hb->period_ms = period_ms;
    hb->on_ms = on_ms;
    hb->start_ms = now_ms;
    return true;
}

bool heartbeat_is_on(heartbeat_t *hb, uint32_t now_ms) {
    // Unsigned subtraction gives the elapsed time even after now_ms has wrapped.
    uint32_t elapsed = now_ms - hb->start_ms;
    // Moving start_ms forward keeps the phase; "now_ms % period" would jump at the wrap.
    hb->start_ms += elapsed - (elapsed % hb->period_ms);
    return (elapsed % hb->period_ms) < hb->on_ms;
}
