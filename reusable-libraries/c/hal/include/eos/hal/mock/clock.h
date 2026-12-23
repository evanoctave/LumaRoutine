/**
 * @file mock/clock.h
 * @brief Fake time that moves only when told to (or when code under test waits).
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_CLOCK_H
#define EOS_HAL_MOCK_CLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/clock.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Mock time source. */
typedef struct {
    uint64_t now_us;          /**< full-width time; the interface truncates it */
    uint32_t auto_advance_us; /**< added after every millis/micros call, so polling loops end */
} eos_hal_mock_clock_t;

/** Start at @p start_us (choose a value near a wrap point to test wraparound). */
eos_status_t eos_hal_mock_clock_init(eos_hal_mock_clock_t *m, uint64_t start_us);
/** Handle to give to the code under test. Its delays advance fake time and return at once. */
eos_hal_clock_t eos_hal_mock_clock_iface(eos_hal_mock_clock_t *m);
/** Let time pass. */
eos_status_t eos_hal_mock_clock_advance(eos_hal_mock_clock_t *m, uint64_t us);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_CLOCK_H */
