/**
 * @file button.c
 * @brief The button machine of button.h: a const table, its guards and its actions.
 */
#include "button.h"

#include <stddef.h>

/*
 * Every event carries the current time in its data word. Unsigned subtraction gives the right
 * elapsed time even when the millisecond counter has wrapped between the two readings.
 */
static bool is_stable(const void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    const button_t *btn = ctx;
    (void)event;
    return (uint32_t)now - btn->edge_ms >= btn->debounce_ms;
}

static bool is_long(const void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    const button_t *btn = ctx;
    (void)event;
    return (uint32_t)now - btn->press_ms >= btn->long_ms;
}

static void mark_edge(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    btn->edge_ms = (uint32_t)now;
}

static void count_glitch(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    (void)now;
    btn->glitches++;
}

static void confirm_press(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    (void)now;
    btn->press_ms = btn->edge_ms;
}

static void report_short(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    (void)now;
    /* Held time ends at the release edge, not at the end of the debounce window. */
    btn->report(btn->user, BUTTON_SHORT_PRESS, btn->edge_ms - btn->press_ms);
}

/*
 * A transition action, not an entry action of BTN_HELD: a release bounce leaves BTN_HELD and
 * comes back, which would run the entry action again and report the long press twice.
 */
static void report_long(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    btn->report(btn->user, BUTTON_LONG_PRESS, (uint32_t)now - btn->press_ms);
}

static void report_long_release(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event, uintptr_t now)
{
    button_t *btn = ctx;
    (void)fsm;
    (void)event;
    (void)now;
    btn->report(btn->user, BUTTON_LONG_RELEASE, btn->edge_ms - btn->press_ms);
}

static const eos_fsm_transition_t rows[] = {
    /* from                      event        next                       guard      action */
    {BTN_IDLE,                  BTN_EV_DOWN, BTN_DEBOUNCE_PRESS,        NULL,      mark_edge},
    {BTN_DEBOUNCE_PRESS,        BTN_EV_UP,   BTN_IDLE,                  NULL,      count_glitch},
    {BTN_DEBOUNCE_PRESS,        BTN_EV_TICK, BTN_PRESSED,               is_stable, confirm_press},
    {BTN_PRESSED,               BTN_EV_UP,   BTN_DEBOUNCE_RELEASE,      NULL,      mark_edge},
    {BTN_PRESSED,               BTN_EV_TICK, BTN_HELD,                  is_long,   report_long},
    {BTN_DEBOUNCE_RELEASE,      BTN_EV_DOWN, BTN_PRESSED,               NULL,      NULL},
    {BTN_DEBOUNCE_RELEASE,      BTN_EV_TICK, BTN_IDLE,                  is_stable, report_short},
    {BTN_HELD,                  BTN_EV_UP,   BTN_DEBOUNCE_HELD_RELEASE, NULL,      mark_edge},
    {BTN_DEBOUNCE_HELD_RELEASE, BTN_EV_DOWN, BTN_HELD,                  NULL,      NULL},
    {BTN_DEBOUNCE_HELD_RELEASE, BTN_EV_TICK, BTN_IDLE,                  is_stable,
     report_long_release},
};

_Static_assert(sizeof(rows) / sizeof(rows[0]) == BUTTON_ROW_COUNT, "update BUTTON_ROW_COUNT");

static const char *const state_names[BTN_STATE_COUNT] = {
    [BTN_IDLE] = "IDLE",
    [BTN_DEBOUNCE_PRESS] = "DEBOUNCE_PRESS",
    [BTN_PRESSED] = "PRESSED",
    [BTN_DEBOUNCE_RELEASE] = "DEBOUNCE_RELEASE",
    [BTN_HELD] = "HELD",
    [BTN_DEBOUNCE_HELD_RELEASE] = "DEBOUNCE_HELD_RELEASE",
};

static const char *const event_names[BTN_EV_COUNT] = {
    [BTN_EV_DOWN] = "DOWN", [BTN_EV_UP] = "UP", [BTN_EV_TICK] = "TICK",
};

static const eos_fsm_def_t button_def = {
    .transitions = rows,
    .num_transitions = BUTTON_ROW_COUNT,
    .state_names = state_names,
    .event_names = event_names,
    .num_states = BTN_STATE_COUNT,
    .num_events = BTN_EV_COUNT,
    .initial = BTN_IDLE,
};

eos_status_t button_init(button_t *btn, uint32_t debounce_ms, uint32_t long_ms,
                         button_report_fn report, void *user)
{
    if (btn == NULL || report == NULL || long_ms <= debounce_ms) {
        return EOS_ERR_ARG;
    }
    *btn = (button_t){.report = report, .user = user,
                      .debounce_ms = debounce_ms, .long_ms = long_ms};

    eos_status_t st = eos_fsm_init(&btn->fsm, &button_def, btn);
    if (st != EOS_OK) {
        return st;
    }
    return eos_fsm_start(&btn->fsm);
}

/* TICK is ignored in most states, so "not found" is normal here, not a failure. */
static eos_status_t feed(button_t *btn, eos_fsm_event_t event, uint32_t now_ms)
{
    eos_status_t st = eos_fsm_dispatch(&btn->fsm, event, now_ms);
    return (st == EOS_ERR_NOT_FOUND) ? EOS_OK : st;
}

eos_status_t button_sample(button_t *btn, bool down, uint32_t now_ms)
{
    if (btn == NULL) {
        return EOS_ERR_ARG;
    }
    if (down != btn->last_level) {
        btn->last_level = down;
        eos_status_t st = feed(btn, down ? BTN_EV_DOWN : BTN_EV_UP, now_ms);
        if (st != EOS_OK) {
            return st;
        }
    }
    return feed(btn, BTN_EV_TICK, now_ms);
}
