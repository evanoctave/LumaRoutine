#include "pump.h"

#include "motor.h"

/* Requests from interrupt handlers. Each is a whole byte of its own, written with a single
 * store: a bit-field would share its word, and every write to a bit-field is a load, modify
 * and store of that word. */
static volatile bool s_stop_request;
static volatile bool s_occlusion;

/* Flags that only the main loop writes. */
typedef struct {
    uint32_t motor_on      : 1;     /* a dose is running */
    uint32_t phase         : 2;     /* stepper phase */
    uint32_t display_dirty : 1;     /* the front panel needs a redraw */
    uint32_t alarm_lamp    : 1;
} pump_flags_t;

static volatile pump_flags_t s_flags;
static volatile pump_stats_t s_stats;
static uint32_t s_steps_left;
static uint32_t s_panel;            /* what the front panel currently shows */

void pump_init(void)
{
    s_flags = (pump_flags_t){ 0 };
    s_stop_request = false;
    s_occlusion = false;
    s_stats.steps = 0u;
    s_stats.stops_handled = 0u;
    s_stats.occlusions_handled = 0u;
    s_stats.doses_completed = 0u;
    s_steps_left = 0u;
    s_panel = 0u;
    motor_release();
}

void pump_isr_stop_button(void)
{
    s_stop_request = true;
}

void pump_isr_occlusion(void)
{
    s_occlusion = true;
}

static void halt_motor(void)
{
    s_flags.motor_on = 0u;
    s_steps_left = 0u;
    motor_release();
    s_flags.display_dirty = 1u;
}

void pump_start(uint32_t steps)
{
    if (s_flags.motor_on || steps == 0u) {
        return;
    }
    s_steps_left = steps;
    s_flags.alarm_lamp = 0u;
    s_flags.motor_on = 1u;
    s_flags.display_dirty = 1u;
}

static void refresh_panel(void)
{
    s_panel = (s_steps_left / 200u) | ((uint32_t)s_flags.alarm_lamp << 31);
}

void pump_poll(void)
{
    if (s_stop_request) {
        s_stop_request = false;
        halt_motor();
        s_stats.stops_handled++;
    }
    if (s_occlusion) {
        s_occlusion = false;
        halt_motor();
        s_flags.alarm_lamp = 1u;
        s_stats.occlusions_handled++;
    }
    if (s_flags.motor_on) {
        s_flags.phase = s_flags.phase + 1u;
        motor_apply(s_flags.phase);
        s_stats.steps++;
        s_flags.display_dirty = 1u;
        if (--s_steps_left == 0u) {
            halt_motor();
            s_stats.doses_completed++;
        }
    }
    if (s_flags.display_dirty) {
        s_flags.display_dirty = 0u;
        refresh_panel();
    }
}

bool pump_running(void)
{
    return s_flags.motor_on != 0u;
}

const volatile pump_stats_t *pump_stats(void)
{
    return &s_stats;
}
