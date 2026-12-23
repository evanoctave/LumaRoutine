/* control.c - thermostat, run-time limit and alarms. */
#include "control.h"

void control_set(output_t *out, int on)
{
    if (out->on != on) {
        out->on = on;
        out->switches++;
        out->drive(out, on);
    }
}

/* Thermostat with hysteresis; on_for > 0 means "this rule wants its output on". */
static void step_heating(rule_t *r)
{
    int temp = r->sensor->value;
    int on   = r->on_for > 0;

    if (temp <= r->on_below) {
        on = 1;
    } else if (temp >= r->off_above) {
        on = 0;
    }
    if (on && r->max_on > 0 && r->on_for >= r->max_on) {
        on = 0;                     /* one tick of rest */
    }
    r->on_for = on ? r->on_for + 1 : 0;
}

/* An output shared by several rules is on while any of them asks for it. */
static int demanded(const plan_t *plan, const output_t *out)
{
    for (size_t i = 0; i < plan->count; i++) {
        const rule_t *r = &plan->rules[i];

        if ((r->output == out && r->on_for > 0) || (r->alarm == out && r->alarming)) {
            return 1;
        }
    }
    return 0;
}

void control_step(plan_t *plan)
{
    for (size_t i = 0; i < plan->count; i++) {
        rule_t *r = &plan->rules[i];

        step_heating(r);
        r->alarming = r->alarm != NULL && r->sensor->value < r->alarm_below;
    }
    for (size_t i = 0; i < plan->count; i++) {
        output_t *out   = plan->rules[i].output;
        output_t *alarm = plan->rules[i].alarm;

        control_set(out, demanded(plan, out));
        if (alarm != NULL) {
            control_set(alarm, demanded(plan, alarm));
        }
    }
}
