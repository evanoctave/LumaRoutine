/* Exercise 10: 64-bit time from a 32-bit counter plus a software high word.
 * The "hardware" is a simulation that can let time pass between any two reads. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static uint64_t sim_time;      /* true time                                    */
static uint32_t high;          /* incremented by the simulated update handler  */
static bool uif;               /* pending update flag                          */
static bool masked;            /* true: the handler cannot run                 */
static int reads_left;         /* inject a time jump before the n-th read      */
static uint64_t jump;

static void irq_if_allowed(void)
{
    if (uif && !masked) {
        uif = false;
        high++;
    }
}

static void tick_before_read(void)
{
    if (reads_left > 0 && --reads_left == 0) {
        if ((uint32_t)sim_time + jump > 0xFFFFFFFFu) {
            uif = true;
        }
        sim_time += jump;
    }
    irq_if_allowed();
}

static uint32_t read_high(void) { tick_before_read(); return high; }
static uint32_t read_cnt(void)  { tick_before_read(); return (uint32_t)sim_time; }
static bool     read_uif(void)  { tick_before_read(); return uif; }

static uint64_t micros64(void)
{
    uint32_t h1, h2, cnt;
    bool pending;
    do {
        h1 = read_high();
        cnt = read_cnt();
        pending = read_uif();
        if (pending) {
            cnt = read_cnt();          /* certainly from after the wrap */
        }
        h2 = read_high();
    } while (h1 != h2);                /* the handler ran in between: start again */
    return ((uint64_t)(h1 + (pending ? 1u : 0u)) << 32) | cnt;
}

static uint64_t naive(void)
{
    uint32_t h = read_high();
    return ((uint64_t)h << 32) | read_cnt();
}

/* Returns true if every injection point gives a value between the true time before and after. */
static bool survives(uint64_t (*fn)(void), bool mask)
{
    for (int at = 1; at <= 6; at++) {
        sim_time = 0xFFFFFFFEu;
        high = 0;
        uif = false;
        masked = mask;
        reads_left = at;
        jump = 5;
        uint64_t before = sim_time;
        uint64_t got = fn();
        if (got < before || got > sim_time) {
            return false;
        }
    }
    return true;
}

int main(void)
{
    assert(survives(micros64, false));
    assert(survives(micros64, true));
    assert(!survives(naive, false));
    assert(!survives(naive, true));
    puts("ex10: ok (naive version fails, micros64 passes)");
    return 0;
}
