/* Dosing: volume -> motor steps, with a back-pressure trace for field service. */
#include "pump.h"
#include "events.h"

static pump_status_t s_status;
static int16_t       s_trace[PUMP_TRACE_SAMPLES];   /* kPa, ring */
static uint32_t      s_trace_next;

/* Stand-in for the pressure sensor on the outlet tube: a repeatable ripple that follows the
 * rollers, on a slowly rising base as the tube ages. */
static int16_t read_pressure(uint32_t sample)
{
    uint32_t phase = sample % 24u;
    uint32_t ripple = (phase < 12u) ? phase : 24u - phase;
    return (int16_t)(40u + ripple * 3u + (sample / 256u));
}

static void trace_dose(uint32_t steps)
{
    /* one sample every 200 steps */
    for (uint32_t done = 0; done < steps; done += 200u) {
        int16_t p = read_pressure(s_trace_next);
        s_trace[s_trace_next % PUMP_TRACE_SAMPLES] = p;
        s_trace_next++;
        if (p > s_status.peak_pressure) {
            s_status.peak_pressure = p;
        }
    }
}

void pump_init(uint32_t steps_per_ml)
{
    s_trace_next = 0;
    s_status.steps_per_ml = steps_per_ml;
    s_status.total_x10 = 0;
    s_status.doses = 0;
    s_status.peak_pressure = 0;
}

uint32_t pump_dose(uint32_t time_s, uint16_t volume_x10, const char *tag)
{
    if (volume_x10 == 0u || volume_x10 > PUMP_MAX_DOSE_X10) {
        events_add(EVENT_REFUSED, time_s, volume_x10, 0u, tag);
        return 0u;
    }
    uint32_t steps = (volume_x10 * s_status.steps_per_ml) / 10u;

    /* The stepper is driven by a timer channel; a real board would start it here. */
    trace_dose(steps > 200000u ? 200000u : steps);

    s_status.total_x10 += volume_x10;
    s_status.doses++;
    events_add(EVENT_DOSE, time_s, volume_x10, steps, tag);
    return steps;
}

uint32_t pump_mean_pressure(void)
{
    uint32_t n = (s_trace_next < PUMP_TRACE_SAMPLES) ? s_trace_next : PUMP_TRACE_SAMPLES;
    int32_t sum = 0;
    for (uint32_t i = 0; i < n; i++) {
        sum += s_trace[i];
    }
    return (n == 0u) ? 0u : (uint32_t)(sum / (int32_t)n);
}

const pump_status_t *pump_status(void)
{
    return &s_status;
}
