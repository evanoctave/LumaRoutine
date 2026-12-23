/**
 * @file timing_host.h
 * @brief Clock port for hosted systems (Linux, macOS): ticks from the POSIX monotonic clock.
 *
 * This is the only part of eos_timing that needs an operating system. It uses
 * `clock_gettime(CLOCK_MONOTONIC)` (POSIX.1-2001; available on Linux and on macOS 10.12 and
 * later), which counts from an arbitrary starting point, never jumps when the wall-clock time is
 * adjusted, and is therefore the right clock for measuring intervals. Do not build this file for
 * a microcontroller: write a three-line clock function for your tick source instead.
 *
 * The 64-bit operating-system time is truncated to the 32-bit tick type, so these ticks wrap
 * exactly like a firmware tick counter (every 49.7 days for milliseconds, every 71.6 minutes for
 * microseconds). The starting value is whatever the machine's uptime happens to be - code under
 * test meets arbitrary tick values, including ones close to the wraparound.
 */
#ifndef EOS_TIMING_HOST_H
#define EOS_TIMING_HOST_H

#include "eos/timing.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief ::eos_timing_now_fn returning monotonic time in milliseconds. `ctx` is ignored.
 *
 * Thread-safe (no shared state). One system call or vDSO call per read.
 */
eos_timing_tick_t eos_timing_host_now_ms(void *ctx);

/** @brief ::eos_timing_now_fn returning monotonic time in microseconds. `ctx` is ignored. */
eos_timing_tick_t eos_timing_host_now_us(void *ctx);

/**
 * @brief Bind `clk` to the millisecond host clock.
 * @return EOS_OK, or EOS_ERR_ARG when `clk` is NULL.
 */
eos_status_t eos_timing_host_clock_ms(eos_timing_clock_t *clk);

/**
 * @brief Bind `clk` to the microsecond host clock.
 * @return EOS_OK, or EOS_ERR_ARG when `clk` is NULL.
 */
eos_status_t eos_timing_host_clock_us(eos_timing_clock_t *clk);

/**
 * @brief Block the calling thread for at least `ms` milliseconds (`nanosleep`, restarted when a
 *        signal interrupts it). For examples and host main loops; never call it in firmware.
 */
void eos_timing_host_sleep_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif /* EOS_TIMING_HOST_H */
