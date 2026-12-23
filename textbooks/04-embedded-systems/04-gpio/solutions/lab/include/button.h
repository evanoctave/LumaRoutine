/**
 * @file button.h
 * @brief Reference solution of lab task B: the lab header with button_t filled in.
 */
#ifndef LAB_BUTTON_H
#define LAB_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool     active_low;   /**< true: an electrical 0 on the pin means "pressed" */
    uint16_t press_ms;     /**< the pin must read "pressed" continuously this long to be believed */
    uint16_t release_ms;   /**< the pin must read "released" continuously this long to be believed */
} button_cfg_t;

typedef enum { BUTTON_EVENT_NONE, BUTTON_EVENT_PRESSED, BUTTON_EVENT_RELEASED } button_event_t;

typedef struct {
    button_cfg_t cfg;
    bool         pressed;    /**< debounced state */
    bool         pending;    /**< the raw input disagrees with `pressed` and is being timed */
    uint32_t     since_ms;   /**< timestamp of the first disagreeing sample of this run */
} button_t;

void button_init(button_t *b, const button_cfg_t *cfg);
button_event_t button_update(button_t *b, bool pin_level, uint32_t now_ms);
bool button_is_pressed(const button_t *b);

#endif /* LAB_BUTTON_H */
