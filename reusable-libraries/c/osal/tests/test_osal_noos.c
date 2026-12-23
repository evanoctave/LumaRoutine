/**
 * @file test_osal_noos.c
 * @brief Tests of the no-OS port on the host, against a simulated machine.
 *
 * The four platform hooks are implemented here by a tiny model of a microcontroller:
 *  - an interrupt-enable flag,
 *  - a millisecond tick that only advances while interrupts are enabled (a masked tick
 *    interrupt cannot run),
 *  - one interrupt source whose handler can be scheduled for a tick or raised at once; a
 *    request that arrives while interrupts are masked stays pending until they are restored.
 *
 * Time is simulated, so these tests may assert exact durations without being timing-dependent.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/osal.h"
#include "utest.h"

/* ---- simulated machine ------------------------------------------------------------------ */

static struct {
    uint32_t now_ms;
    bool irq_enabled;
    unsigned idle_calls;
    unsigned idle_calls_while_masked;
    void (*handler)(void); /* the interrupt handler, or NULL */
    bool irq_pending;      /* raised while masked; delivered when interrupts are restored */
    bool irq_scheduled;    /* handler should fire when now_ms reaches irq_at_ms */
    uint32_t irq_at_ms;
    unsigned handler_runs;
} sim;

static void sim_reset(uint32_t start_ms)
{
    sim.now_ms = start_ms;
    sim.irq_enabled = true;
    sim.idle_calls = 0;
    sim.idle_calls_while_masked = 0;
    sim.handler = NULL;
    sim.irq_pending = false;
    sim.irq_scheduled = false;
    sim.irq_at_ms = 0;
    sim.handler_runs = 0;
}

static void sim_run_handler(void)
{
    /* Like real hardware, the handler runs with this interrupt source masked. */
    sim.irq_pending = false;
    sim.irq_enabled = false;
    sim.handler_runs++;
    sim.handler();
    sim.irq_enabled = true;
}

/* An interrupt request arrives now. */
static void sim_raise_irq(void)
{
    if (sim.irq_enabled) {
        sim_run_handler();
    } else {
        sim.irq_pending = true;
    }
}

static void sim_schedule_irq(void (*handler)(void), uint32_t at_ms)
{
    sim.handler = handler;
    sim.irq_scheduled = true;
    sim.irq_at_ms = at_ms;
}

uint32_t eos_osal_noos_irq_save(void)
{
    const uint32_t previous = sim.irq_enabled ? 1u : 0u;
    sim.irq_enabled = false;
    return previous;
}

void eos_osal_noos_irq_restore(uint32_t state)
{
    sim.irq_enabled = (state != 0u);
    if (sim.irq_enabled && sim.irq_pending) {
        sim_run_handler();
    }
}

uint32_t eos_osal_noos_tick_ms(void)
{
    return sim.now_ms;
}

/* One call models one millisecond of waiting. */
void eos_osal_noos_idle(void)
{
    sim.idle_calls++;
    if (!sim.irq_enabled) {
        sim.idle_calls_while_masked++;
        return; /* the tick interrupt is masked: time appears frozen */
    }
    sim.now_ms++;
    if (sim.irq_scheduled && (sim.now_ms == sim.irq_at_ms)) {
        sim.irq_scheduled = false;
        sim_raise_irq();
    }
}

/* ---- objects shared with the simulated interrupt handlers -------------------------------- */

static eos_osal_sem_t g_sem;
static eos_status_t g_handler_status;

static void handler_gives_sem(void)
{
    g_handler_status = eos_osal_sem_give(&g_sem);
}

static void handler_takes_sem_without_waiting(void)
{
    g_handler_status = eos_osal_sem_take(&g_sem, EOS_OSAL_NO_WAIT);
}

/* ---- mutex ------------------------------------------------------------------------------ */

TEST(mutex_rejects_null)
{
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_init(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_destroy(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_lock(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_trylock(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_mutex_unlock(NULL));
}

TEST(mutex_lock_masks_interrupts_until_unlock)
{
    eos_osal_mutex_t m;
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));
    EXPECT_TRUE(sim.irq_enabled);

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&m));
    EXPECT_FALSE(sim.irq_enabled);
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));
    EXPECT_TRUE(sim.irq_enabled);

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_trylock(&m));
    EXPECT_FALSE(sim.irq_enabled);
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));
    EXPECT_TRUE(sim.irq_enabled);
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_destroy(&m));
}

TEST(mutex_misuse_is_reported_and_leaves_the_interrupt_state_alone)
{
    eos_osal_mutex_t m;
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_unlock(&m)); /* not locked */
    EXPECT_TRUE(sim.irq_enabled);

    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&m));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_lock(&m));   /* would wait for itself forever */
    EXPECT_EQ_INT(EOS_ERR_BUSY, eos_osal_mutex_trylock(&m));
    EXPECT_EQ_INT(EOS_ERR_BUSY, eos_osal_mutex_destroy(&m)); /* still locked */
    EXPECT_FALSE(sim.irq_enabled); /* the failed calls must not have re-enabled interrupts */

    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));
    EXPECT_TRUE(sim.irq_enabled);
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_osal_mutex_unlock(&m));
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_destroy(&m));
}

TEST(mutexes_and_critical_sections_nest)
{
    eos_osal_mutex_t outer;
    eos_osal_mutex_t inner;
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&outer));
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&inner));

    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&outer));
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&inner));
    const eos_osal_critical_t cs = eos_osal_critical_enter();
    EXPECT_FALSE(sim.irq_enabled);
    eos_osal_critical_exit(cs);
    EXPECT_FALSE(sim.irq_enabled); /* still inside two mutexes */
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&inner));
    EXPECT_FALSE(sim.irq_enabled); /* releasing the inner one must not unmask */
    EXPECT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&outer));
    EXPECT_TRUE(sim.irq_enabled);
}

TEST(interrupt_raised_while_mutex_is_held_runs_after_unlock)
{
    eos_osal_mutex_t m;
    sim_reset(0);
    sim.handler = handler_gives_sem;
    g_handler_status = EOS_ERR_INTERNAL;
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_init(&m));
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&g_sem, 0, 1));

    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_lock(&m));
    sim_raise_irq();
    EXPECT_EQ_UINT(0u, sim.handler_runs); /* deferred: this is the protection the lock gives */
    EXPECT_EQ_UINT(0u, g_sem.count);      /* read directly: interrupts are masked right now */
    ASSERT_EQ_INT(EOS_OK, eos_osal_mutex_unlock(&m));

    EXPECT_EQ_UINT(1u, sim.handler_runs);
    EXPECT_EQ_INT(EOS_OK, g_handler_status);
    EXPECT_EQ_UINT(1u, eos_osal_sem_count(&g_sem));
}

/* ---- semaphore -------------------------------------------------------------------------- */

TEST(sem_rejects_bad_arguments)
{
    eos_osal_sem_t s;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(NULL, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(&s, 0, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_init(&s, 2, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_destroy(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_give(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_sem_take(NULL, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(NULL));
}

TEST(sem_counts_between_zero_and_max_without_waiting)
{
    eos_osal_sem_t s;
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 1, 2));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_give(&s));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_osal_sem_give(&s));
    EXPECT_EQ_UINT(2u, eos_osal_sem_count(&s));

    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&s, EOS_OSAL_WAIT_FOREVER)); /* available: no wait */
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_osal_sem_take(&s, EOS_OSAL_NO_WAIT));
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&s));

    EXPECT_EQ_UINT(0u, sim.idle_calls); /* nothing above was allowed to poll */
    EXPECT_EQ_UINT(0u, sim.now_ms);
    EXPECT_TRUE(sim.irq_enabled);
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_destroy(&s));

    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, UINT32_MAX, UINT32_MAX));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_osal_sem_give(&s)); /* must not wrap to 0 */
    EXPECT_EQ_UINT(UINT32_MAX, eos_osal_sem_count(&s));
}

TEST(sem_take_times_out_after_exactly_the_timeout)
{
    eos_osal_sem_t s;
    sim_reset(1000);
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_osal_sem_take(&s, 5));
    EXPECT_EQ_UINT(1005u, sim.now_ms);
    EXPECT_EQ_UINT(5u, sim.idle_calls);
    EXPECT_EQ_UINT(0u, sim.idle_calls_while_masked); /* idle hook runs with interrupts on */
    EXPECT_TRUE(sim.irq_enabled);
}

TEST(sem_take_timeout_is_correct_across_tick_wraparound)
{
    eos_osal_sem_t s;
    sim_reset(0xFFFFFFFDu); /* three ticks before the 32-bit counter wraps */
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, 0, 1));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, eos_osal_sem_take(&s, 10));
    EXPECT_EQ_UINT(7u, sim.now_ms); /* 0xFFFFFFFD + 10 == 7 (mod 2^32) */
    EXPECT_EQ_UINT(10u, sim.idle_calls);
}

TEST(sem_take_is_completed_by_an_interrupt_handler)
{
    sim_reset(0xFFFFFFFEu);
    g_handler_status = EOS_ERR_INTERNAL;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&g_sem, 0, 1));
    sim_schedule_irq(handler_gives_sem, 1u); /* three ticks from now, after the wrap */

    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&g_sem, 100));
    EXPECT_EQ_UINT(1u, sim.now_ms); /* returned as soon as the handler gave, not at timeout */
    EXPECT_EQ_INT(EOS_OK, g_handler_status);
    EXPECT_EQ_UINT(0u, eos_osal_sem_count(&g_sem));
}

TEST(sem_give_that_arrives_exactly_at_the_deadline_still_wins)
{
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&g_sem, 0, 1));
    sim_schedule_irq(handler_gives_sem, 5u);
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&g_sem, 5));
    EXPECT_EQ_UINT(5u, sim.now_ms);
}

TEST(sem_take_forever_waits_as_long_as_it_takes)
{
    sim_reset(0);
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&g_sem, 0, 1));
    sim_schedule_irq(handler_gives_sem, 100000u);
    EXPECT_EQ_INT(EOS_OK, eos_osal_sem_take(&g_sem, EOS_OSAL_WAIT_FOREVER));
    EXPECT_EQ_UINT(100000u, sim.now_ms);
}

TEST(sem_can_be_taken_from_an_interrupt_handler_without_waiting)
{
    sim_reset(0);
    sim.handler = handler_takes_sem_without_waiting;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&g_sem, 1, 1));

    sim_raise_irq();
    EXPECT_EQ_INT(EOS_OK, g_handler_status);
    sim_raise_irq();
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, g_handler_status); /* empty: reported at once */
    EXPECT_EQ_UINT(0u, sim.idle_calls);               /* a handler must never poll */
    EXPECT_TRUE(sim.irq_enabled);
}

/* Random gives and takes checked against a plain integer, with a fixed seed so that a failure
 * reproduces. The generator is a 32-bit linear congruential generator (constants from
 * Numerical Recipes): poor randomness, but deterministic on every platform, unlike rand(). */
static uint32_t g_rng_state;

static uint32_t rng_next(void)
{
    g_rng_state = (g_rng_state * 1664525u) + 1013904223u;
    return g_rng_state >> 8;
}

TEST(sem_matches_a_simple_counter_model_under_random_operations)
{
    enum { MAX = 5, STEPS = 20000 };
    eos_osal_sem_t s;
    uint32_t model = 2;
    sim_reset(0xFFFFF000u);
    g_rng_state = 0x5EED1234u;
    ASSERT_EQ_INT(EOS_OK, eos_osal_sem_init(&s, model, MAX));

    for (int i = 0; i < STEPS; i++) {
        const uint32_t before_ms = sim.now_ms;
        const uint32_t choice = rng_next() % 3u;
        if (choice == 0u) {
            const eos_status_t expected = (model < (uint32_t)MAX) ? EOS_OK : EOS_ERR_OVERFLOW;
            ASSERT_EQ_INT(expected, eos_osal_sem_give(&s));
            model += (expected == EOS_OK) ? 1u : 0u;
        } else {
            /* choice 1: no wait; choice 2: a timeout of 1..4 simulated milliseconds */
            const uint32_t timeout = (choice == 1u) ? EOS_OSAL_NO_WAIT : (1u + (rng_next() % 4u));
            const eos_status_t expected = (model > 0u) ? EOS_OK : EOS_ERR_TIMEOUT;
            ASSERT_EQ_INT(expected, eos_osal_sem_take(&s, timeout));
            model -= (expected == EOS_OK) ? 1u : 0u;
            /* Success costs no time; failure costs exactly the timeout. */
            const uint32_t expected_wait = (expected == EOS_OK) ? 0u : timeout;
            ASSERT_EQ_UINT(expected_wait, (uint32_t)(sim.now_ms - before_ms));
        }
        ASSERT_EQ_UINT(model, eos_osal_sem_count(&s));
        ASSERT_TRUE(sim.irq_enabled);
    }
}

/* ---- thread, time, critical section ----------------------------------------------------- */

static void never_called(void *arg)
{
    *(int *)arg = 1;
}

TEST(threads_are_reported_as_unsupported)
{
    eos_osal_thread_t t = {0};
    int ran = 0;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(NULL, NULL, never_called, &ran));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_create(&t, NULL, NULL, &ran));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_osal_thread_create(&t, NULL, never_called, &ran));
    EXPECT_EQ_INT(0, ran); /* "unsupported" must not mean "ran it synchronously" */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_osal_thread_join(NULL));
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_osal_thread_join(&t));
    EXPECT_EQ_STR("", eos_osal_thread_name(&t));
}

TEST(sleep_polls_the_tick_and_survives_wraparound)
{
    sim_reset(0xFFFFFFFCu);
    eos_osal_sleep_ms(0);
    EXPECT_EQ_UINT(0u, sim.idle_calls);

    eos_osal_sleep_ms(7);
    EXPECT_EQ_UINT(3u, sim.now_ms); /* 0xFFFFFFFC + 7 == 3 (mod 2^32) */
    EXPECT_EQ_UINT(7u, sim.idle_calls);

    eos_osal_yield();
    EXPECT_EQ_UINT(8u, sim.idle_calls); /* yield is exactly one idle call */
}

TEST(clock_reads_the_tick_and_elapsed_is_wrap_safe)
{
    sim_reset(0xFFFFFFF0u);
    const uint32_t start = eos_osal_now_ms();
    EXPECT_EQ_UINT(0xFFFFFFF0u, start);
    sim.now_ms = 0x00000010u; /* 32 ms later, on the other side of the wrap */
    EXPECT_EQ_UINT(0x10u, eos_osal_now_ms());
    EXPECT_EQ_UINT(32u, eos_osal_elapsed_ms(start));
}

TEST(critical_section_restores_the_previous_state_not_enabled)
{
    sim_reset(0);
    const eos_osal_critical_t outer = eos_osal_critical_enter();
    EXPECT_FALSE(sim.irq_enabled);
    const eos_osal_critical_t inner = eos_osal_critical_enter();
    eos_osal_critical_exit(inner);
    EXPECT_FALSE(sim.irq_enabled); /* an "enable" instead of a "restore" would fail here */
    eos_osal_critical_exit(outer);
    EXPECT_TRUE(sim.irq_enabled);
}

int main(void)
{
    RUN_TEST(mutex_rejects_null);
    RUN_TEST(mutex_lock_masks_interrupts_until_unlock);
    RUN_TEST(mutex_misuse_is_reported_and_leaves_the_interrupt_state_alone);
    RUN_TEST(mutexes_and_critical_sections_nest);
    RUN_TEST(interrupt_raised_while_mutex_is_held_runs_after_unlock);
    RUN_TEST(sem_rejects_bad_arguments);
    RUN_TEST(sem_counts_between_zero_and_max_without_waiting);
    RUN_TEST(sem_take_times_out_after_exactly_the_timeout);
    RUN_TEST(sem_take_timeout_is_correct_across_tick_wraparound);
    RUN_TEST(sem_take_is_completed_by_an_interrupt_handler);
    RUN_TEST(sem_give_that_arrives_exactly_at_the_deadline_still_wins);
    RUN_TEST(sem_take_forever_waits_as_long_as_it_takes);
    RUN_TEST(sem_can_be_taken_from_an_interrupt_handler_without_waiting);
    RUN_TEST(sem_matches_a_simple_counter_model_under_random_operations);
    RUN_TEST(threads_are_reported_as_unsupported);
    RUN_TEST(sleep_polls_the_tick_and_survives_wraparound);
    RUN_TEST(clock_reads_the_tick_and_elapsed_is_wrap_safe);
    RUN_TEST(critical_section_restores_the_previous_state_not_enabled);
    return UTEST_REPORT();
}
