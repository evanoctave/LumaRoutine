/**
 * @file ticktime.h
 * @brief Conversions between a free-running tick counter and human time (chapter 1.01 lab).
 *
 * A "tick" is one period of a periodic timer. A system that ticks at tick_hz counts
 * tick_hz ticks per second. All functions are pure integer arithmetic: no floating point,
 * no dynamic memory, no global state.
 *
 * The declarations below are the contract and are complete: do not change a name, a type or
 * a parameter. What is missing is everything that makes this file a well-behaved header.
 *
 * TODO(lab) Task 2: make this header self-contained and safe to include more than once.
 */

/** A duration split into calendar-style fields. */
struct tt_duration {
    uint64_t days;    /**< whole days */
    uint8_t hours;    /**< 0..23 */
    uint8_t minutes;  /**< 0..59 */
    uint8_t seconds;  /**< 0..59 */
    uint16_t millis;  /**< 0..999, truncated (never rounded up) */
};

/**
 * @brief Convert a delay in milliseconds to ticks, rounding UP.
 *
 * Rounding up guarantees that waiting the returned number of ticks never waits less than
 * the requested time.
 *
 * @param ms      delay in milliseconds
 * @param tick_hz tick rate in ticks per second
 * @return ceil(ms * tick_hz / 1000); UINT32_MAX if that does not fit in 32 bits;
 *         0 if tick_hz is 0
 */
uint32_t tt_ms_to_ticks(uint32_t ms, uint32_t tick_hz);

/**
 * @brief Convert a tick count to milliseconds, rounding DOWN.
 * @param ticks   number of ticks
 * @param tick_hz tick rate in ticks per second
 * @return floor(ticks * 1000 / tick_hz); UINT32_MAX if that does not fit in 32 bits;
 *         0 if tick_hz is 0
 */
uint32_t tt_ticks_to_ms(uint32_t ticks, uint32_t tick_hz);

/**
 * @brief Has a timeout expired, given a free-running 32-bit tick counter?
 *
 * The counter wraps from UINT32_MAX to 0. The answer must be correct across that wrap, as
 * long as fewer than 2^32 ticks have really passed since @p start.
 *
 * @param now     current counter value
 * @param start   counter value when the timeout was started
 * @param timeout length of the timeout in ticks
 * @return true when at least @p timeout ticks have passed since @p start
 */
bool tt_expired(uint32_t now, uint32_t start, uint32_t timeout);

/**
 * @brief Split a tick count into days, hours, minutes, seconds and milliseconds.
 * @param ticks   number of ticks (64-bit, so that long uptimes fit)
 * @param tick_hz tick rate in ticks per second
 * @return the duration; every field is 0 if tick_hz is 0
 */
struct tt_duration tt_split(uint64_t ticks, uint32_t tick_hz);
