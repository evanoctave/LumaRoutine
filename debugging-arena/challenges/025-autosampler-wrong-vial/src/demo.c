/* Bench firmware: the autosampler's measuring sequence on a model of the mechanics.
 * For each sample: turn the carousel to vial N, lower the probe, read, raise the probe.
 * The carousel drive is stiff at some positions; DRAG_TICKS says how long it hangs before
 * it gets going on each move (measured on the unit that was returned). */
#include <stddef.h>
#include <stdint.h>

#include "motion.h"
#include "soft_timer.h"
#include "uart_console.h"

#define SAMPLES    10u
#define VIAL_PITCH 400          /* carousel counts between vials */
#define PROBE_DOWN 300
#define SPEED      8            /* counts per tick */

static const uint32_t DRAG_TICKS[SAMPLES + 1u] = {0, 0, 30, 0, 80, 0, 510, 0, 0, 45, 0};

static int32_t g_position[AXIS_COUNT];
static int g_direction[AXIS_COUNT];
static uint32_t g_drag;

static unsigned g_sample;
static unsigned g_wrong;
static unsigned g_skipped;
static int g_finished;

int32_t hal_encoder_read(unsigned axis)
{
    return axis < AXIS_COUNT ? g_position[axis] : 0;
}

void hal_motor_set(unsigned axis, int direction)
{
    if (axis < AXIS_COUNT) {
        g_direction[axis] = direction;
    }
}

static void mechanics_step(void)
{
    for (unsigned a = 0; a < AXIS_COUNT; a++) {
        if (a == AXIS_CAROUSEL && g_direction[a] != 0 && g_drag > 0) {
            g_drag--;
            continue;
        }
        g_position[a] += SPEED * g_direction[a];
    }
}

static void log_line(const char *text, unsigned value)
{
    console_puts("t=");
    console_put_u32(timer_now());
    console_puts(" ms  sample ");
    console_put_u32(g_sample);
    console_puts(": ");
    console_puts(text);
    if (value != 0) {
        console_put_u32(value);
    }
}

static void carousel_done(void *ctx, unsigned axis, move_status_t status);

static void next_sample(void)
{
    if (g_sample == SAMPLES) {
        g_finished = 1;
        return;
    }
    g_sample++;
    g_drag = DRAG_TICKS[g_sample];
    motion_start(AXIS_CAROUSEL, (int32_t)g_sample * VIAL_PITCH, carousel_done, NULL);
}

static void probe_up_done(void *ctx, unsigned axis, move_status_t status)
{
    (void)ctx;
    (void)axis;
    (void)status;
    next_sample();
}

static void probe_down_done(void *ctx, unsigned axis, move_status_t status)
{
    (void)ctx;
    (void)axis;
    if (status == MOVE_OK) {
        /* what the probe really sees is whatever vial is under it */
        unsigned vial = (unsigned)((g_position[AXIS_CAROUSEL] + VIAL_PITCH / 2) / VIAL_PITCH);
        log_line("measured vial ", vial);
        if (vial != g_sample) {
            g_wrong++;
            console_puts("   <-- bench check: WRONG VIAL");
        }
        console_puts("\n");
    }
    motion_start(AXIS_PROBE, 0, probe_up_done, NULL);
}

static void carousel_done(void *ctx, unsigned axis, move_status_t status)
{
    (void)ctx;
    (void)axis;
    if (status != MOVE_OK) {
        log_line("carousel timeout, sample skipped\n", 0);
        g_skipped++;
        next_sample();
        return;
    }
    motion_start(AXIS_PROBE, PROBE_DOWN, probe_down_done, NULL);
}

int main(void)
{
    console_init();
    timer_init();
    motion_init();
    next_sample();

    for (uint32_t i = 0; i < 20000u && !g_finished; i++) {
        mechanics_step();
        motion_poll();
        timer_tick();
    }

    console_puts(g_finished ? "run complete: " : "run STUCK: ");
    console_put_u32(g_wrong);
    console_puts(" wrong vial(s), ");
    console_put_u32(g_skipped);
    console_puts(" skipped\n");
    return (g_finished && g_wrong == 0) ? 0 : 1;
}
