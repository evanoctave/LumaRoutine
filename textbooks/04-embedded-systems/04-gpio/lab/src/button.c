/* Lab task B: timestamp-based debouncer. Requirements B1..B8 are in ../lab.md.
 * Design the contents of button_t in include/button.h first; draw the state diagram on paper
 * before you write the transitions. No globals, no static variables.
 */
#include "button.h"

void button_init(button_t *b, const button_cfg_t *cfg)
{
    /* TODO(lab) */
    b->cfg = *cfg;
}

button_event_t button_update(button_t *b, bool pin_level, uint32_t now_ms)
{
    /* TODO(lab) */
    (void)b;
    (void)pin_level;
    (void)now_ms;
    return BUTTON_EVENT_NONE;
}

bool button_is_pressed(const button_t *b)
{
    /* TODO(lab) */
    (void)b;
    return false;
}
