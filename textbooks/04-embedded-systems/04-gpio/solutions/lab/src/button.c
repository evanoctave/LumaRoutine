/* Reference solution of lab task B. See NOTES.md for the reasoning. */
#include "button.h"

void button_init(button_t *b, const button_cfg_t *cfg)
{
    b->cfg = *cfg;
    b->pressed = false;
    b->pending = false;
    b->since_ms = 0u;
}

button_event_t button_update(button_t *b, bool pin_level, uint32_t now_ms)
{
    const bool raw_pressed = (pin_level != b->cfg.active_low);

    if (raw_pressed == b->pressed) {
        b->pending = false;                 /* agreement: any candidate was a bounce (B3) */
        return BUTTON_EVENT_NONE;
    }
    if (!b->pending) {                      /* first disagreeing sample starts the clock */
        b->pending = true;
        b->since_ms = now_ms;
    }
    const uint32_t need_ms = raw_pressed ? b->cfg.press_ms : b->cfg.release_ms;
    /* Modulo-2^32 subtraction gives the elapsed time across a counter wrap (B6). */
    if ((uint32_t)(now_ms - b->since_ms) < need_ms) {
        return BUTTON_EVENT_NONE;
    }
    b->pressed = raw_pressed;
    b->pending = false;
    return raw_pressed ? BUTTON_EVENT_PRESSED : BUTTON_EVENT_RELEASED;
}

bool button_is_pressed(const button_t *b)
{
    return b->pressed;
}
