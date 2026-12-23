/**
 * @file timing_host.c
 * @brief Host clock port: POSIX `clock_gettime(CLOCK_MONOTONIC)` and `nanosleep`.
 */

/* With -std=c11 (no GNU extensions) glibc hides POSIX declarations unless a feature-test macro
 * asks for them. It must be defined before the first #include. 200809L = POSIX.1-2008. */
#define _POSIX_C_SOURCE 200809L

#include "eos/timing_host.h"

#include <assert.h>
#include <errno.h>
#include <time.h>

/* Monotonic time as a 64-bit count of nanoseconds. */
static uint64_t monotonic_ns(void)
{
    struct timespec ts;
    const int rc = clock_gettime(CLOCK_MONOTONIC, &ts);
    /* The only documented failures are an invalid clock id or a bad pointer; neither can happen
     * here, so a failure is a broken platform, not a runtime condition to handle. */
    assert(rc == 0);
    (void)rc;
    return ((uint64_t)ts.tv_sec * UINT64_C(1000000000)) + (uint64_t)ts.tv_nsec;
}

eos_timing_tick_t eos_timing_host_now_ms(void *ctx)
{
    (void)ctx;
    /* Truncation to 32 bits is the point: the result wraps like a firmware tick counter. */
    return (eos_timing_tick_t)(monotonic_ns() / UINT64_C(1000000));
}

eos_timing_tick_t eos_timing_host_now_us(void *ctx)
{
    (void)ctx;
    return (eos_timing_tick_t)(monotonic_ns() / UINT64_C(1000));
}

eos_status_t eos_timing_host_clock_ms(eos_timing_clock_t *clk)
{
    return eos_timing_clock_init(clk, eos_timing_host_now_ms, NULL);
}

eos_status_t eos_timing_host_clock_us(eos_timing_clock_t *clk)
{
    return eos_timing_clock_init(clk, eos_timing_host_now_us, NULL);
}

void eos_timing_host_sleep_ms(uint32_t ms)
{
    struct timespec remaining;
    remaining.tv_sec = (time_t)(ms / 1000u);
    remaining.tv_nsec = (long)(ms % 1000u) * 1000000L;
    /* nanosleep returns early with EINTR when a signal arrives and writes the unslept time back;
     * loop until the whole interval has passed. */
    while ((nanosleep(&remaining, &remaining) != 0) && (errno == EINTR)) {
    }
}
