/* Test harness: owns the handlers, drives the interrupts and checks your functions.
 * QEMU runs it with -icount, so interrupt arrival depends on executed instructions rather
 * than on host speed: a given binary behaves the same way on every run. */
#include "board.h"
#include "events.h"

#define VALUE_A 0x90000001u      /* large values: the 64-bit sum carries often */
#define VALUE_B 0x70000003u
#define ROUNDS  20000u

static volatile uint32_t g_calls_a, g_calls_b, g_urgent_runs;
static int g_failures;

void SysTick_Handler(void) { events_record(EVENT_A, VALUE_A); g_calls_a++; }
void TIM4_IRQHandler(void) { events_record(EVENT_B, VALUE_B); g_calls_b++; }
void TIM2_IRQHandler(void) { g_urgent_runs++; }

static void check(const char *what, int ok)
{
    put_str(ok ? "PASS " : "FAIL "); put_str(what); put_str("\n");
    g_failures += !ok;
}

static int empty(const events_snapshot_t *s)
{
    return s->count[0] == 0u && s->count[1] == 0u && s->sum == 0u;
}

static void test_setup(void)
{
    check("priority of source A (SysTick)", SCB->SHP[11] == (EVENTS_PRIO_A << 4));
    check("priority of source B (TIM4)", NVIC->IP[TIM4_IRQn] == (EVENTS_PRIO_B << 4));
    check("TIM4 enabled in the NVIC", (NVIC->ISER[0] & (1u << TIM4_IRQn)) != 0u);
}

static void test_single_event(void)
{
    events_snapshot_t s;
    events_take(&s);
    pend_now(TIM4_IRQn);
    events_take(&s);
    check("one event is counted once", s.count[0] == 0u && s.count[1] == 1u && s.sum == VALUE_B);
    events_take(&s);
    check("take resets the totals", empty(&s));
}

static void test_masks_preserved(void)
{
    events_snapshot_t s;

    events_record(EVENT_A, 1u);
    events_take(&s);
    check("BASEPRI is 0 again afterwards", __get_BASEPRI() == 0u);

    __disable_irq();
    events_record(EVENT_A, 1u);
    events_take(&s);
    uint32_t primask = __get_PRIMASK();
    __enable_irq();
    check("a caller's PRIMASK stays set", primask == 1u);

    NVIC_SetPriority(TIM2_IRQn, 4u);
    NVIC_EnableIRQ(TIM2_IRQn);
    __set_BASEPRI(3u << 4);               /* caller is already stricter than you need */
    __ISB();
    pend_now(TIM2_IRQn);                  /* level 4: must stay masked throughout */
    events_record(EVENT_A, 1u);
    events_take(&s);
    uint32_t ran_early = g_urgent_runs, basepri = __get_BASEPRI();
    __set_BASEPRI(0u);
    __ISB();
    check("a caller's stricter BASEPRI is never lowered", ran_early == 0u && basepri == 0x30u);
}

static void test_under_interrupt_load(void)
{
    events_snapshot_t s;
    uint32_t total_a = 0, total_b = 0, torn = 0;
    uint64_t total_sum = 0;

    events_take(&s);
    g_calls_a = g_calls_b = 0;
    SysTick->LOAD = 997u;
    SysTick->VAL = 0u;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk
                    | SysTick_CTRL_ENABLE_Msk;

    for (uint32_t i = 0; i <= ROUNDS; i++) {
        if (i == ROUNDS) {
            SysTick->CTRL = 0u;           /* last pass drains what is left */
            __DSB();
            __ISB();
        } else {
            SysTick->LOAD = 400u + (i * 37u) % 1013u;   /* sweep the arrival point */
            pend_now(TIM4_IRQn);
        }
        events_take(&s);
        torn += s.sum != (uint64_t)s.count[0] * VALUE_A + (uint64_t)s.count[1] * VALUE_B;
        total_a += s.count[0];
        total_b += s.count[1];
        total_sum += s.sum;
    }

    show_u32("     events raised, A: ", g_calls_a);
    show_u32("     events raised, B: ", g_calls_b);
    show_u32("     lost from A     : ", g_calls_a - total_a);
    show_u32("     lost from B     : ", g_calls_b - total_b);
    show_u32("     torn snapshots  : ", torn);
    check("both sources were exercised", g_calls_a > 1000u && g_calls_b == ROUNDS);
    check("no event lost or duplicated", total_a == g_calls_a && total_b == g_calls_b);
    check("every snapshot is self-consistent", torn == 0u);
    check("total sum is exact",
          total_sum == (uint64_t)g_calls_a * VALUE_A + (uint64_t)g_calls_b * VALUE_B);
}

int main(void)
{
    events_irq_init();
    test_setup();
    if (g_failures == 0) {
        test_single_event();
        test_masks_preserved();
        test_under_interrupt_load();
    }
    put_str(g_failures == 0 ? "\nALL TESTS PASSED\n" : "\nTESTS FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
