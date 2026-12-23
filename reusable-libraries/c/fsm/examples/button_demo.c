/**
 * @file button_demo.c
 * @brief Runs the button machine against a scripted, bouncing waveform and prints every
 *        transition. On a target, the loop body would read a GPIO pin once per millisecond.
 */
#include <stdio.h>

#include "button.h"

typedef struct {
    uint32_t at_ms;
    bool down;
} edge_t;

/* A short press with contact bounce on both edges, a 2 ms glitch, then a long press. */
static const edge_t script[] = {
    {10, true},    {12, false}, {13, true},  {200, false}, {202, true}, {203, false},
    {400, true},   {402, false},
    {600, true},   {1900, false},
};

static void on_report(void *user, button_report_t report, uint32_t held_ms)
{
    static const char *const names[] = {"SHORT_PRESS", "LONG_PRESS", "LONG_RELEASE"};
    (void)user;
    printf("             report: %s (held %u ms)\n", names[report], (unsigned)held_ms);
}

static void on_trace(void *trace_ctx, const eos_fsm_t *fsm, eos_fsm_state_t from,
                     eos_fsm_event_t event, eos_fsm_state_t to, size_t row)
{
    const uint32_t *now = trace_ctx;
    printf("t=%4u ms  %-21s --%-4s--> %s (row %zu)\n", (unsigned)*now,
           eos_fsm_state_name(fsm, from), eos_fsm_event_name(fsm, event),
           eos_fsm_state_name(fsm, to), row);
}

int main(void)
{
    button_t btn;
    uint32_t now = 0;
    size_t next_edge = 0;
    bool level = false;

    if (button_init(&btn, 20u, 1000u, on_report, NULL) != EOS_OK ||
        eos_fsm_set_trace(&btn.fsm, on_trace, &now) != EOS_OK) {
        return 1;
    }
    for (now = 0; now < 2000u; now++) {
        if (next_edge < sizeof(script) / sizeof(script[0]) && script[next_edge].at_ms == now) {
            level = script[next_edge].down;
            next_edge++;
        }
        if (button_sample(&btn, level, now) != EOS_OK) {
            return 1;
        }
    }
    printf("glitches rejected: %u\n", (unsigned)btn.glitches);
    return 0;
}
