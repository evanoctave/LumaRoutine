/*
 * bug_dangling.c - DELIBERATE BUG (undefined behaviour). Built by `make all`, run only by
 * `make bug-dangling`; never run by `make run` or `make test`.
 *
 * The address of a local escapes by being passed to a function that stores it, a path
 * neither gcc 13 nor clang 18 diagnoses at -O0. After the function returns the pointer still holds the old address
 * (a dangling pointer), and the bytes it points at belong to whichever call comes next.
 *
 * See it:   make bug-dangling          (plain build: wrong data, no crash)
 *           make SAN=1 bug-dangling    (AddressSanitizer: stack-use-after-return)
 */
#include <stdio.h>

struct reading {
    int millivolts;
    int channel;
};

/* A tiny "driver" that remembers the most recent reading by address, not by value. */
static const struct reading *g_latest;

static void publish(const struct reading *r)
{
    g_latest = r; /* fine on its own: the bug is in what the caller passes */
}

/* BUG: hands the address of an automatic object to code that keeps it. */
static void sample_adc(void)
{
    struct reading r = {3300, 2};

    publish(&r);
} /* r's lifetime ends here; g_latest now dangles */

/* An unrelated function whose frame lands on the same stack bytes. It fills its own locals
 * with a recognisable value, -1000, to make the reuse visible. */
static int unrelated_work(void)
{
    volatile int scratch[64];
    int i;
    int sum = 0;

    for (i = 0; i < 64; i++) {
        scratch[i] = -1000;
    }
    for (i = 0; i < 64; i++) {
        sum += scratch[i];
    }
    return sum;
}

int main(void)
{
    int sum;

    sample_adc();
    sum = unrelated_work();

    /* Undefined behaviour: reads an object whose lifetime has ended. */
    printf("reading: %d mV on channel %d (expected 3300 mV on channel 2), work = %d\n",
           g_latest->millivolts, g_latest->channel, sum);
    return 0;
}
