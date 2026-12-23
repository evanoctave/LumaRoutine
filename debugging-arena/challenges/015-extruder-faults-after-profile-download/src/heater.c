/* heater.c - proportional control with a crude thermal model standing in for the barrel. */
#include "heater.h"

#include <stddef.h>

#include "params.h"

#define AMBIENT   220   /* 22.0 degC */
#define GAIN_DIV    4   /* 1 percent duty per 0.4 degC of error */

static struct {
    heater_report_fn report;
    heater_status_t  status;
    uint32_t         step_ticks;
} s_heater;

void heater_init(heater_report_fn report)
{
    s_heater.report = report;
    s_heater.status = (heater_status_t){ .temperature = AMBIENT, .setpoint = AMBIENT };
    s_heater.step_ticks = 0;
}

void heater_start(void)
{
    s_heater.status.running = 1;
    s_heater.status.step = 0;
    s_heater.step_ticks = 0;
}

static uint8_t drive_for(int16_t setpoint, int16_t temperature)
{
    int32_t duty = (setpoint - temperature) / GAIN_DIV;
    if (duty < 0) {
        duty = 0;
    } else if (duty > 100) {
        duty = 100;
    }
    return (uint8_t)duty;
}

static void advance_profile(void)
{
    s_heater.step_ticks++;
    if (s_heater.step_ticks >= TICKS_PER_STEP) {
        s_heater.step_ticks = 0;
        if (s_heater.status.step + 1u < PROFILE_POINTS) {
            s_heater.status.step++;
        }
    }
}

void heater_tick(void)
{
    heater_status_t *st = &s_heater.status;

    st->tick++;
    st->setpoint = st->running ? params_get(st->step) : AMBIENT;
    st->duty = drive_for(st->setpoint, st->temperature);
    /* heating proportional to drive, cooling proportional to the excess over ambient */
    st->temperature = (int16_t)(st->temperature + st->duty / 4 - (st->temperature - AMBIENT) / 128);
    if (st->running) {
        advance_profile();
    }
    if (st->tick % TICKS_PER_REPORT == 0u && s_heater.report != NULL) {
        s_heater.report(st);
    }
}
