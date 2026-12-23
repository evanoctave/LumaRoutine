/**
 * @file timing_demo.c
 * @brief A cooperative main loop built from the eos_timing pieces, running on the host clock.
 *
 * This is the shape of a bare-metal "super loop": no threads, no blocking calls except one short
 * sleep that stands in for "wait for the next interrupt". On a microcontroller only two things
 * change: the clock function returns your tick counter, and the sleep becomes a wait-for-
 * interrupt instruction. Run it with:  make && ./build/timing_demo   (takes about 1.2 seconds)
 */
#include <stdbool.h>
#include <stdio.h>

#include "eos/timing.h"
#include "eos/timing_host.h"

/* Everything the callbacks need, passed through the timers' `ctx` pointer instead of globals. */
struct app {
    eos_timing_clock_t clock_ms;
    eos_timing_tick_t started_at;
    eos_timing_bucket_t report_limit; /* at most 2 "sensor" lines at once, then 1 per 300 ms */
    unsigned heartbeats;
    unsigned samples;
    unsigned samples_reported;
    bool done;
};

static unsigned long uptime_ms(const struct app *app)
{
    return (unsigned long)eos_timing_elapsed(eos_timing_now(&app->clock_ms), app->started_at);
}

/* Periodic, every 250 ms. */
static void heartbeat_cb(eos_timing_timer_t *timer, void *ctx)
{
    struct app *app = (struct app *)ctx;
    app->heartbeats++;
    printf("[%5lu ms] heartbeat %u (periods skipped so far: %lu)\n", uptime_ms(app),
           app->heartbeats, (unsigned long)eos_timing_timer_overruns(timer));
}

/* Periodic, every 20 ms: far too often to print each one, so a token bucket rations the output. */
static void sample_cb(eos_timing_timer_t *timer, void *ctx)
{
    struct app *app = (struct app *)ctx;
    (void)timer;
    app->samples++;
    if (eos_timing_bucket_take(&app->report_limit, 1u) == EOS_OK) {
        app->samples_reported++;
        printf("[%5lu ms] sensor sample %u\n", uptime_ms(app), app->samples);
    }
}

/* One-shot, 1000 ms after start: ends the demo. */
static void shutdown_cb(eos_timing_timer_t *timer, void *ctx)
{
    struct app *app = (struct app *)ctx;
    (void)timer;
    printf("[%5lu ms] shutdown timer fired\n", uptime_ms(app));
    app->done = true;
}

int main(void)
{
    struct app app = {0};
    eos_timing_clock_t clock_us;
    eos_timing_timers_t timers;
    eos_timing_timer_t heartbeat;
    eos_timing_timer_t sample;
    eos_timing_timer_t shutdown;
    eos_timing_stopwatch_t loop_time; /* how long one pass of the loop body takes, in us */
    eos_timing_timeout_t startup;
    eos_timing_stats_t stats;

    if ((eos_timing_host_clock_ms(&app.clock_ms) != EOS_OK) ||
        (eos_timing_host_clock_us(&clock_us) != EOS_OK)) {
        return 1;
    }
    app.started_at = eos_timing_now(&app.clock_ms);

    /* Return values are checked once, here: every argument below is a valid constant, so a
     * failure would be a programming error, and the demo should say so rather than limp on. */
    bool ok = true;
    ok = ok && (eos_timing_timers_init(&timers, &app.clock_ms) == EOS_OK);
    ok = ok && (eos_timing_timer_init(&heartbeat, heartbeat_cb, &app) == EOS_OK);
    ok = ok && (eos_timing_timer_init(&sample, sample_cb, &app) == EOS_OK);
    ok = ok && (eos_timing_timer_init(&shutdown, shutdown_cb, &app) == EOS_OK);
    ok = ok && (eos_timing_timer_start_periodic(&timers, &heartbeat, 250u) == EOS_OK);
    ok = ok && (eos_timing_timer_start_periodic(&timers, &sample, 20u) == EOS_OK);
    ok = ok && (eos_timing_timer_start_once(&timers, &shutdown, 1000u) == EOS_OK);
    ok = ok && (eos_timing_bucket_init(&app.report_limit, &app.clock_ms, 2u, 1u, 300u) == EOS_OK);
    ok = ok && (eos_timing_stopwatch_init(&loop_time, &clock_us) == EOS_OK);
    ok = ok && (eos_timing_timeout_start(&startup, &app.clock_ms, 100u) == EOS_OK);
    if (!ok) {
        fprintf(stderr, "timing_demo: initialisation failed\n");
        return 1;
    }

    bool startup_announced = false;
    while (!app.done) {
        (void)eos_timing_stopwatch_start(&loop_time);

        (void)eos_timing_timers_process(&timers);
        if (!startup_announced && eos_timing_timeout_expired(&startup)) {
            startup_announced = true;
            printf("[%5lu ms] startup timeout of 100 ms expired\n", uptime_ms(&app));
        }

        (void)eos_timing_stopwatch_stop(&loop_time);

        /* Sleep until the next timer is due instead of spinning. In firmware this is where the
         * processor would wait for an interrupt. Capped at 10 ms so the loop stays responsive
         * to work that does not come from a timer. */
        eos_timing_tick_t until_next = 10u;
        if ((eos_timing_timers_next(&timers, &until_next) != EOS_OK) || (until_next > 10u)) {
            until_next = 10u;
        }
        if (until_next > 0u) {
            eos_timing_host_sleep_ms(until_next);
        }
    }

    printf("\n%u heartbeats, %u samples taken, %u reported (rate-limited)\n", app.heartbeats,
           app.samples, app.samples_reported);
    if (eos_timing_stopwatch_stats(&loop_time, &stats) == EOS_OK) {
        printf("loop body over %lu passes: last %lu us, min %lu us, max %lu us, mean %lu us\n",
               (unsigned long)stats.count, (unsigned long)stats.last, (unsigned long)stats.min,
               (unsigned long)stats.max, (unsigned long)stats.mean);
    }
    return 0;
}
