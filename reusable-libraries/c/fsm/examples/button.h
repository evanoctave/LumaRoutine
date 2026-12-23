/**
 * @file button.h
 * @brief Example machine: a debounced push button with long-press detection.
 *
 * The caller samples the input (a GPIO read on a target, a script on the host) and passes the
 * level and a millisecond counter to button_sample(). Nothing here touches hardware.
 */
#ifndef EXAMPLE_BUTTON_H
#define EXAMPLE_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

#include "eos/fsm.h"

enum {
    BTN_IDLE,                  /**< Released and stable. */
    BTN_DEBOUNCE_PRESS,        /**< Contact closed, not yet for long enough. */
    BTN_PRESSED,               /**< Accepted press, shorter than the long-press time so far. */
    BTN_DEBOUNCE_RELEASE,      /**< Contact opened while pressed. */
    BTN_HELD,                  /**< Long press reported, still down. */
    BTN_DEBOUNCE_HELD_RELEASE, /**< Contact opened while held. */
    BTN_STATE_COUNT
};

enum { BTN_EV_DOWN, BTN_EV_UP, BTN_EV_TICK, BTN_EV_COUNT };

/** Number of rows in the transition table (tests use it to check coverage). */
#define BUTTON_ROW_COUNT 10u

typedef enum {
    BUTTON_SHORT_PRESS,  /**< Released before the long-press time. */
    BUTTON_LONG_PRESS,   /**< Still down when the long-press time expired. */
    BUTTON_LONG_RELEASE  /**< Released after a long press. */
} button_report_t;

/** Called for every report; `held_ms` counts from the edge that started the press. */
typedef void (*button_report_fn)(void *user, button_report_t report, uint32_t held_ms);

typedef struct {
    eos_fsm_t fsm;
    button_report_fn report;
    void *user;
    uint32_t debounce_ms;
    uint32_t long_ms;
    uint32_t edge_ms;  /**< Time of the latest accepted-or-pending edge. */
    uint32_t press_ms; /**< Time of the edge that started the current press. */
    uint32_t glitches; /**< Presses rejected as shorter than the debounce time. */
    bool last_level;   /**< Previous sample, to turn levels into edges. */
} button_t;

/**
 * @brief Initialize and start the button machine.
 * @return ::EOS_OK, or ::EOS_ERR_ARG for a NULL pointer/callback or `long_ms <= debounce_ms`.
 */
eos_status_t button_init(button_t *btn, uint32_t debounce_ms, uint32_t long_ms,
                         button_report_fn report, void *user);

/**
 * @brief Feed one sample. `down` is true while the contact is closed; `now_ms` is a free-running
 *        millisecond counter and may wrap.
 * @return ::EOS_OK or ::EOS_ERR_ARG.
 */
eos_status_t button_sample(button_t *btn, bool down, uint32_t now_ms);

#endif /* EXAMPLE_BUTTON_H */
