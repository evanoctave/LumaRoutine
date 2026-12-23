/* Host tests for the chapter examples. Plain checks and an exit status; no framework. */
#include <stdio.h>

#include "capture.h"
#include "swtime.h"
#include "swtimer.h"
#include "timebase.h"
#include "timer_model.h"

static int failures;
#define CHECK(c)                                                          \
    do {                                                                  \
        if (!(c)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);           \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static void test_swtime(void)
{
    sw_timeout_t t = timeout_begin(0xFFFFFFF0u, 100u);      /* deadline lies past the wrap */
    CHECK(!timeout_expired(t, 0xFFFFFFF0u));
    CHECK(!timeout_expired(t, 0xFFFFFFFFu));
    CHECK(!timeout_expired(t, 83u));                        /* 99 ticks elapsed */
    CHECK(timeout_expired(t, 84u));                         /* 100 ticks elapsed */
    CHECK(timeout_remaining(t, 83u) == 1u);
    CHECK(timeout_remaining(t, 5000u) == 0u);
    CHECK(deadline_reached(84u, 84u));
    CHECK(!deadline_reached(0xFFFFFFF0u, 84u));
    CHECK(deadline_reached(5u, 0xFFFFFFFEu));
}

static void test_timebase(void)
{
    timebase_t tb;
    CHECK(timebase_first_fit(16000000u, 50u, 0xFFFFu, &tb) && tb.psc == 4u && tb.arr == 63999u);
    CHECK(timebase_first_fit(16000000u, 1u, 0xFFFFFFFFu, &tb) && tb.psc == 0u
          && tb.arr == 15999999u);
    CHECK(!timebase_first_fit(16000000u, 12000000u, 0xFFFFu, &tb));
    CHECK(!timebase_first_fit(16000000u, 0u, 0xFFFFu, &tb));
}

static int fired[8], nfired;
static void record(void *arg) { if (nfired < 8) { fired[nfired++] = *(int *)arg; } }

static void test_swtimer(void)
{
    swlist_t l = {0};
    swtimer_t a = {0}, b = {0}, c = {0};
    int ida = 1, idb = 2, idc = 3;
    swtimer_start(&l, &a, 30u, 0u, record, &ida);
    swtimer_start(&l, &b, 10u, 10u, record, &idb);
    swtimer_start(&l, &c, 20u, 0u, record, &idc);
    swtimer_stop(&l, &c);
    swtimer_advance(&l, 9u);
    CHECK(nfired == 0);
    swtimer_advance(&l, 26u);     /* t=35: b@10, b@20, a@30, b@30 */
    CHECK(nfired == 4 && fired[0] == 2 && fired[1] == 2 && fired[2] == 1 && fired[3] == 2);
    CHECK(!a.armed && b.armed && l.head == &b && b.delta == 5u);
}

static void test_capture(void)
{
    CHECK(capture_extend(3u, 0x1234u, false) == 0x31234u);
    CHECK(capture_extend(3u, 0x0002u, true) == 0x40002u);   /* wrapped, then captured */
    CHECK(capture_extend(3u, 0xFFFEu, true) == 0x3FFFEu);   /* captured, then wrapped */
}

static void test_model(void)
{
    for (int center = 0; center <= 1; center++) {
        timer_model_t t = {0};
        t.center = (center != 0);
        tm_init(&t, 100u, 25u);
        int high = 0, period = center ? 200 : 101;
        for (int i = 0; i < period; i++) {
            high += tm_output(&t) ? 1 : 0;
            (void)tm_step(&t);
        }
        CHECK(t.cnt == 0u && !t.down);
        CHECK(high == (center ? 50 : 25));
    }
}

int main(void)
{
    test_swtime();
    test_timebase();
    test_swtimer();
    test_capture();
    test_model();
    printf("%s (%d failure(s))\n", failures ? "FAILED" : "all tests passed", failures);
    return failures ? 1 : 0;
}
