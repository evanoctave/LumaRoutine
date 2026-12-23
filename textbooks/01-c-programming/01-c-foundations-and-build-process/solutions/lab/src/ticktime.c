/* solutions/lab/src/ticktime.c - reference solution for the chapter 1.01 lab. */
#include "ticktime.h"

#define MS_PER_SECOND      1000u
#define SECONDS_PER_MINUTE 60u
#define SECONDS_PER_HOUR   3600u
#define SECONDS_PER_DAY    86400u

/* Clamp a 64-bit intermediate result into the 32-bit return type. Internal linkage: this
 * helper is an implementation detail and must not appear in the header. */
static uint32_t saturate_u32(uint64_t value)
{
    return (value > UINT32_MAX) ? UINT32_MAX : (uint32_t)value;
}

uint32_t tt_ms_to_ticks(uint32_t ms, uint32_t tick_hz)
{
    if (tick_hz == 0u) {
        return 0u;
    }
    /* The product of two 32-bit values needs up to 64 bits. The cast is applied to ONE
     * operand BEFORE the multiplication; casting the finished 32-bit product would be too
     * late. Largest value: (2^32-1)^2 + 999 < 2^64, so the addition cannot overflow. */
    uint64_t product = (uint64_t)ms * tick_hz;
    return saturate_u32((product + (MS_PER_SECOND - 1u)) / MS_PER_SECOND);
}

uint32_t tt_ticks_to_ms(uint32_t ticks, uint32_t tick_hz)
{
    if (tick_hz == 0u) {
        return 0u;
    }
    return saturate_u32((uint64_t)ticks * MS_PER_SECOND / tick_hz);
}

bool tt_expired(uint32_t now, uint32_t start, uint32_t timeout)
{
    /* Unsigned subtraction is defined to wrap modulo 2^32, so now - start is the number of
     * ticks that have passed even when the counter has wrapped between the two readings.
     * The cast matters on a platform where int is wider than 32 bits: there uint32_t
     * operands would be promoted to int and the difference could be negative. */
    return (uint32_t)(now - start) >= timeout;
}

struct tt_duration tt_split(uint64_t ticks, uint32_t tick_hz)
{
    struct tt_duration d = {0};

    if (tick_hz == 0u) {
        return d;
    }
    /* Divide first: ticks * 1000 could overflow 64 bits, but the remainder is below
     * tick_hz < 2^32, so remainder * 1000 always fits. */
    uint64_t total_seconds = ticks / tick_hz;
    uint64_t remainder = ticks % tick_hz;

    d.millis = (uint16_t)(remainder * MS_PER_SECOND / tick_hz);
    d.days = total_seconds / SECONDS_PER_DAY;

    uint32_t second_of_day = (uint32_t)(total_seconds % SECONDS_PER_DAY); /* 0..86399 */
    d.hours = (uint8_t)(second_of_day / SECONDS_PER_HOUR);
    d.minutes = (uint8_t)(second_of_day % SECONDS_PER_HOUR / SECONDS_PER_MINUTE);
    d.seconds = (uint8_t)(second_of_day % SECONDS_PER_MINUTE);
    return d;
}
