/**
 * @file button.h
 * @brief Timestamp-based button debouncer. Interface for lab task B.
 *
 * The function prototypes and the two public types (button_cfg_t, button_event_t) are fixed:
 * the tests are written against them. The CONTENTS of button_t are yours to design.
 * Requirements B1..B8 are in ../lab.md.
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
    /* TODO(lab): add the state your debouncer needs. No pointers to heap memory, no globals:
     * two button_t objects must be completely independent. */
} button_t;

/** Start in the debounced state "released", whatever the pin reads at that moment. */
void button_init(button_t *b, const button_cfg_t *cfg);

/**
 * Feed one sample.
 * @param pin_level  electrical level read from the pin (true = high)
 * @param now_ms     free-running millisecond counter; it wraps from 0xFFFFFFFF to 0
 * @return the event that this sample completed, or BUTTON_EVENT_NONE
 */
button_event_t button_update(button_t *b, bool pin_level, uint32_t now_ms);

/** Debounced state. */
bool button_is_pressed(const button_t *b);

#endif /* LAB_BUTTON_H */
