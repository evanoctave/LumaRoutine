/* Acceptance tests. You should not need to edit this file. */
#include <stdio.h>

#include "pwmplan.h"
#include "tpool.h"

static int failures, checks;
#define CHECK(c)                                                          \
    do {                                                                  \
        checks++;                                                         \
        if (!(c)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);           \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static bool plan(uint32_t clk, uint64_t mhz, unsigned bits, pp_align_t al, uint64_t steps,
                 pp_plan_t *out)
{
    pp_request_t r = { clk, mhz, bits, al, steps };
    return pp_plan(&r, out);
}

static void test_clock(void)
{
    CHECK(pp_timer_clock_hz(16000000u, 1u, false) == 16000000u);
    CHECK(pp_timer_clock_hz(180000000u, 4u, false) == 90000000u);
    CHECK(pp_timer_clock_hz(180000000u, 2u, false) == 180000000u);
    CHECK(pp_timer_clock_hz(160000000u, 8u, false) == 40000000u);
    CHECK(pp_timer_clock_hz(180000000u, 4u, true) == 180000000u);
    CHECK(pp_timer_clock_hz(160000000u, 8u, true) == 80000000u);
    CHECK(pp_timer_clock_hz(160000000u, 3u, false) == 0u);
    CHECK(pp_timer_clock_hz(160000000u, 0u, true) == 0u);
}

static void test_plan(void)
{
    pp_plan_t p = {0};
    CHECK(plan(16000000u, 50000u, 16u, PP_EDGE, 1000u, &p));
    CHECK(p.psc == 4u && p.arr == 63999u && p.actual_mhz == 50000u && p.steps == 64000u);
    /* 1 Hz: the first prescaler that fits is not exact; a larger one is. */
    CHECK(plan(16000000u, 1000u, 16u, PP_EDGE, 2u, &p));
    CHECK(p.psc == 249u && p.arr == 63999u && p.actual_mhz == 1000u);
    CHECK(plan(16000000u, 1000u, 32u, PP_EDGE, 2u, &p));
    CHECK(p.psc == 0u && p.arr == 15999999u);
    CHECK(plan(90000000u, 20000000u, 16u, PP_CENTER, 1000u, &p));
    CHECK(p.psc == 0u && p.arr == 2250u && p.actual_mhz == 20000000u && p.steps == 2251u);
    CHECK(plan(90000000u, 7000000u, 16u, PP_EDGE, 2u, &p));
    CHECK(p.psc == 0u && p.arr == 12856u && p.actual_mhz == 7000078u);
    CHECK(plan(16000000u, 8000000000u, 16u, PP_EDGE, 2u, &p));      /* 8 MHz */
    CHECK(p.psc == 0u && p.arr == 1u);
    CHECK(plan(16000000u, 50u, 16u, PP_EDGE, 2u, &p));              /* 0.05 Hz */
    CHECK(p.actual_mhz == 50u && (uint64_t)(p.psc + 1u) * (p.arr + 1u) >= 316000000u);

    pp_plan_t keep = { 7u, 7u, 7u, 7u };
    CHECK(!plan(16000000u, 20000000u, 16u, PP_EDGE, 1000u, &keep)); /* only 800 steps */
    CHECK(!plan(16000000u, 9000000000u, 16u, PP_EDGE, 2u, &keep));  /* > 1 % off      */
    CHECK(!plan(16000000u, 0u, 16u, PP_EDGE, 2u, &keep));
    CHECK(!plan(0u, 1000u, 16u, PP_EDGE, 2u, &keep));
    CHECK(!plan(16000000u, 1000u, 24u, PP_EDGE, 2u, &keep));
    CHECK(keep.psc == 7u && keep.arr == 7u);
}

static void test_ccr(void)
{
    CHECK(pp_duty_to_ccr(999u, 0u, PP_EDGE) == 0u);
    CHECK(pp_duty_to_ccr(999u, 5000u, PP_EDGE) == 500u);
    CHECK(pp_duty_to_ccr(999u, 10000u, PP_EDGE) == 1000u);
    CHECK(pp_duty_to_ccr(999u, 20000u, PP_EDGE) == 1000u);
    CHECK(pp_duty_to_ccr(2250u, 5000u, PP_CENTER) == 1125u);
    CHECK(pp_duty_to_ccr(15999999u, 2500u, PP_EDGE) == 4000000u);
    CHECK(pp_duty_to_ccr(2u, 5000u, PP_EDGE) == 2u);                /* 1.5 rounds up */
    CHECK(pp_pulse_to_ccr(16000000u, 15u, 1500000u) == 1500u);
    CHECK(pp_pulse_to_ccr(90000000u, 89u, 1000500u) == 1001u);
    CHECK(pp_pulse_to_ccr(180000000u, 0u, 20000000000u) == 3600000000u);
}

/* ---- timer pool, driven by a fake clock ---------------------------------------------- */

static uint32_t now;
static uint32_t fake_clock(void *ctx) { (void)ctx; return now; }

static int order_log[32], n_log;
static uint32_t last_missed;
static void note(void *arg, uint32_t missed)
{
    last_missed = missed;
    if (n_log < 32) { order_log[n_log++] = *(int *)arg; }
}

static tpool_t tp;
static tp_handle_t self_h, victim_h;
static int one = 1, two = 2, three = 3;

static void cancel_both(void *arg, uint32_t missed)
{
    note(arg, missed);
    (void)tp_cancel(&tp, self_h);
    (void)tp_cancel(&tp, victim_h);
}

static void restart_zero(void *arg, uint32_t missed)
{
    note(arg, missed);
    (void)tp_start(&tp, 0u, 0u, restart_zero, arg);
}

static void reset(uint32_t t0)
{
    now = t0;
    n_log = 0;
    last_missed = 99u;
    tp_init(&tp, fake_clock, 0);
}

static void test_pool(void)
{
    uint32_t due = 1234u;
    reset(0xFFFFFFF0u);                                     /* 16 ticks before the wrap */
    CHECK(!tp_next_due(&tp, &due) && due == 1234u);
    CHECK(tp_start(&tp, 100u, 0u, note, &one) != TP_INVALID);
    CHECK(tp_start(&tp, 5u, 0u, note, &two) != TP_INVALID);
    CHECK(tp_start(&tp, 100u, 0u, note, &three) != TP_INVALID);
    CHECK(tp_next_due(&tp, &due) && due == 5u);
    CHECK(tp_poll(&tp) == 0u);
    now += 5u;
    CHECK(tp_poll(&tp) == 1u && order_log[0] == 2 && last_missed == 0u);
    now += 94u;
    CHECK(tp_poll(&tp) == 0u);
    now += 50u;                                             /* overdue, counter wrapped */
    CHECK(tp_next_due(&tp, &due) && due == 0u);
    CHECK(tp_poll(&tp) == 2u && order_log[1] == 1 && order_log[2] == 3);

    reset(1000u);                                           /* periodic: grid and misses */
    tp_handle_t h = tp_start(&tp, 10u, 10u, note, &one);
    now = 1013u;
    CHECK(tp_poll(&tp) == 1u && last_missed == 0u);
    CHECK(tp_next_due(&tp, &due) && due == 7u);             /* 1020, not 1023 */
    now = 1055u;                                            /* 1020 30 40 50 elapsed */
    CHECK(tp_poll(&tp) == 1u && last_missed == 3u);
    CHECK(tp_next_due(&tp, &due) && due == 5u);
    CHECK(tp_cancel(&tp, h));
    CHECK(!tp_cancel(&tp, h));
    CHECK(!tp_cancel(&tp, TP_INVALID));

    reset(0u);                                              /* capacity and stale handles */
    tp_handle_t hs[TP_CAPACITY];
    for (unsigned i = 0; i < TP_CAPACITY; i++) {
        hs[i] = tp_start(&tp, 10u, 0u, note, &one);
        CHECK(hs[i] != TP_INVALID);
    }
    CHECK(tp_start(&tp, 10u, 0u, note, &one) == TP_INVALID);
    CHECK(tp_cancel(&tp, hs[3]));
    tp_handle_t fresh = tp_start(&tp, 10u, 0u, note, &two);
    CHECK(fresh != TP_INVALID && fresh != hs[3]);
    CHECK(!tp_cancel(&tp, hs[3]));
    CHECK(tp_cancel(&tp, fresh));
    now = 10u;
    CHECK(tp_poll(&tp) == TP_CAPACITY - 1u);
    CHECK(!tp_cancel(&tp, hs[0]));
    CHECK(tp_start(&tp, 0x80000000u, 0u, note, &one) == TP_INVALID);
    CHECK(tp_start(&tp, 1u, 0x80000000u, note, &one) == TP_INVALID);
    CHECK(tp_start(&tp, 1u, 0u, 0, &one) == TP_INVALID);

    reset(0u);                                              /* cancel from a callback */
    self_h = tp_start(&tp, 5u, 5u, cancel_both, &one);
    victim_h = tp_start(&tp, 5u, 0u, note, &two);
    now = 5u;
    CHECK(tp_poll(&tp) == 1u && n_log == 1);
    CHECK(!tp_next_due(&tp, &due));

    reset(0u);                                              /* start from a callback */
    CHECK(tp_start(&tp, 1u, 0u, restart_zero, &one) != TP_INVALID);
    now = 1u;
    CHECK(tp_poll(&tp) == 1u);
    CHECK(tp_poll(&tp) == 1u && n_log == 2);
}

int main(void)
{
    test_clock();
    test_plan();
    test_ccr();
    test_pool();
    printf("%d/%d checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
