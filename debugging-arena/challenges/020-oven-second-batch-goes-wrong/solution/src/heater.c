#include "heater.h"

#include <stdbool.h>

#include "oven_hw.h"
#include "swtimer.h"

#define RAMP_PERIOD_MS 10u
#define KP_PERMILLE_PER_DECIC 12
#define HOLD_FEEDFORWARD_DIV  2         /* losses grow with temperature: bias ~ T / 2 */

/* State shared between heater_soft_start() and the ramp timer. */
typedef struct {
    uint32_t      duty;
    uint32_t      target;
    uint32_t      step;
    uint32_t      elapsed_ms;
    volatile bool done;
} ramp_t;

static swtimer_t s_ramp_timer;

static void ramp_tick(void *ctx)
{
    ramp_t *r = ctx;

    r->elapsed_ms += RAMP_PERIOD_MS;
    if (r->done) {
        return;
    }
    r->duty += r->step;
    if (r->duty >= r->target) {
        r->duty = r->target;
        r->done = true;
    }
    oven_pwm_set(r->duty);
}

heater_result_t heater_soft_start(const heater_cfg_t *cfg)
{
    ramp_t ramp = { .duty = 0, .target = cfg->ramp_duty, .step = cfg->ramp_step };

    if (!oven_door_closed()) {
        return HEATER_DOOR_OPEN;
    }

    oven_pwm_set(0);
    swtimer_start(&s_ramp_timer, RAMP_PERIOD_MS, ramp_tick, &ramp);

    heater_result_t result = HEATER_OK;

    while (!ramp.done) {
        swtimer_idle();

        if (!oven_door_closed()) {
            result = HEATER_DOOR_OPEN;
            break;
        }
        if (oven_temp_decic() >= cfg->band_decic) {
            result = HEATER_ALREADY_WARM;
            break;
        }
        if (ramp.elapsed_ms > cfg->ramp_timeout_ms) {
            result = HEATER_TIMEOUT;
            break;
        }
    }

    /* The timer holds a pointer to `ramp`, which lives only as long as this call: there is one
     * way out of the function once the timer runs, and it goes through here. */
    swtimer_stop(&s_ramp_timer);
    if (result == HEATER_DOOR_OPEN || result == HEATER_TIMEOUT) {
        heater_off();
    }
    return result;
}

void heater_regulate(int32_t target_decic)
{
    int32_t error = target_decic - oven_temp_decic();
    int32_t duty = target_decic / HOLD_FEEDFORWARD_DIV / 4 + error * KP_PERMILLE_PER_DECIC;

    if (duty < 0) {
        duty = 0;
    }
    oven_pwm_set((uint32_t)duty);
}

void heater_off(void)
{
    oven_pwm_set(0);
}
