/* lab/src/ticktime.c - chapter 1.01 lab: implement the functions declared in ticktime.h.
 *
 * The bodies below are stubs that only make the file compile. Replace each one. The contract
 * of every function is the documentation comment in include/ticktime.h; the unit tests in
 * tests/test_ticktime.c check exactly that contract.
 */
#include "ticktime.h"

uint32_t tt_ms_to_ticks(uint32_t ms, uint32_t tick_hz)
{
    /* TODO(lab) Task 3: replace this stub. */
    (void)ms;
    (void)tick_hz;
    return 0u;
}

uint32_t tt_ticks_to_ms(uint32_t ticks, uint32_t tick_hz)
{
    /* TODO(lab) Task 3: replace this stub. */
    (void)ticks;
    (void)tick_hz;
    return 0u;
}

bool tt_expired(uint32_t now, uint32_t start, uint32_t timeout)
{
    /* TODO(lab) Task 3: replace this stub. */
    (void)now;
    (void)start;
    (void)timeout;
    return false;
}

struct tt_duration tt_split(uint64_t ticks, uint32_t tick_hz)
{
    /* TODO(lab) Task 3: replace this stub. */
    struct tt_duration d = {0};
    (void)ticks;
    (void)tick_hz;
    return d;
}
