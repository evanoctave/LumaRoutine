/* Bench model of the oven. One millisecond here stands for much more on the real chamber, so
 * that a whole cure cycle runs in a few seconds. */
#include "oven_hw.h"
#include "swtimer.h"

#define AMBIENT_MC 25000

static volatile uint32_t s_duty;
static volatile int32_t  s_temp_mc = AMBIENT_MC;
static volatile uint32_t s_door_timer_ms;
static volatile bool     s_door_closed = true;

void oven_pwm_set(uint32_t permille)
{
    s_duty = (permille > 1000u) ? 1000u : permille;
}

uint32_t oven_pwm_get(void)
{
    return s_duty;
}

int32_t oven_temp_decic(void)
{
    return s_temp_mc / 100;
}

bool oven_door_closed(void)
{
    return s_door_closed;
}

void oven_sim_reset(int32_t temp_decic)
{
    s_duty = 0;
    s_temp_mc = temp_decic * 100;
    s_door_timer_ms = 0;
    s_door_closed = true;
}

void oven_sim_open_door_in(uint32_t ms)
{
    s_door_timer_ms = ms;
}

void board_tick_hook(void)
{
    s_temp_mc += (int32_t)(s_duty / 5u) - (s_temp_mc - AMBIENT_MC) / 2000;
    if (s_door_timer_ms != 0u && --s_door_timer_ms == 0u) {
        s_door_closed = false;
    }
}
