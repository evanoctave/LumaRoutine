/**
 * @file osal_noos.c
 * @brief No-OS port of the eos OSAL: one main loop plus interrupt handlers.
 *
 * Freestanding C11: needs only <stdint.h>, <stddef.h>, <stdbool.h> and the four hooks declared
 * in eos/osal_port_noos.h. No libc calls, no dynamic allocation, no global state.
 *
 * The model: exactly one thread of execution (main) that can be interrupted. So
 *  - "another context" always means an interrupt handler,
 *  - "atomic" means "with interrupts masked",
 *  - "blocking" means "polling until an interrupt handler changes something or time passes".
 */
#include "eos/osal.h"

#if !defined(EOS_OSAL_PORT_NOOS)
#error "osal_noos.c must be compiled with EOS_OSAL_PORT_NOOS defined (or with -ffreestanding)"
#endif

/* ---- mutex ------------------------------------------------------------------------------ */

eos_status_t eos_osal_mutex_init(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    m->saved_irq = 0u;
    m->locked = false;
    return EOS_OK;
}

eos_status_t eos_osal_mutex_destroy(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return m->locked ? EOS_ERR_BUSY : EOS_OK;
}

/* Shared by lock and trylock, which differ only in what they call the failure. With a single
 * thread a held mutex can never be released by "somebody else": whoever finds it locked is the
 * holder (or an interrupt handler that interrupted nobody, since the holder masks interrupts).
 * Waiting would hang forever, so both variants return at once. */
static eos_status_t mutex_acquire(eos_osal_mutex_t *m, eos_status_t status_if_held)
{
    const uint32_t saved = eos_osal_noos_irq_save();
    if (m->locked) {
        eos_osal_noos_irq_restore(saved);
        return status_if_held;
    }
    m->locked = true;
    m->saved_irq = saved;
    /* Interrupts intentionally stay masked: that IS the lock. unlock() restores them. */
    return EOS_OK;
}

eos_status_t eos_osal_mutex_lock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return mutex_acquire(m, EOS_ERR_STATE);
}

eos_status_t eos_osal_mutex_trylock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return mutex_acquire(m, EOS_ERR_BUSY);
}

eos_status_t eos_osal_mutex_unlock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    /* Reading `locked` without masking is safe: if it is true we hold the mutex and interrupts
     * are already masked; if it is false, an interrupt handler that locks the mutex also
     * unlocks it before returning, so main never observes a handler's `true`. */
    if (!m->locked) {
        return EOS_ERR_STATE;
    }
    m->locked = false;
    eos_osal_noos_irq_restore(m->saved_irq);
    return EOS_OK;
}

/* ---- counting semaphore ----------------------------------------------------------------- */

eos_status_t eos_osal_sem_init(eos_osal_sem_t *s, uint32_t initial_count, uint32_t max_count)
{
    if ((s == NULL) || (max_count == 0u) || (initial_count > max_count)) {
        return EOS_ERR_ARG;
    }
    s->count = initial_count;
    s->max = max_count;
    return EOS_OK;
}

eos_status_t eos_osal_sem_destroy(eos_osal_sem_t *s)
{
    return (s == NULL) ? EOS_ERR_ARG : EOS_OK;
}

eos_status_t eos_osal_sem_give(eos_osal_sem_t *s)
{
    if (s == NULL) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_OK;
    /* `count++` is load, add, store. An interrupt between the load and the store whose handler
     * also gives would have its increment overwritten - a lost update. Masking makes the three
     * steps indivisible. The hook calls are also what stops the compiler from keeping `count`
     * in a register across them: it cannot see into them, so it must reload. */
    const uint32_t saved = eos_osal_noos_irq_save();
    if (s->count == s->max) {
        st = EOS_ERR_OVERFLOW;
    } else {
        s->count++;
    }
    eos_osal_noos_irq_restore(saved);
    return st;
}

/* Decrement the counter if it is positive; report whether that happened. */
static bool sem_try_take(eos_osal_sem_t *s)
{
    const uint32_t saved = eos_osal_noos_irq_save();
    const bool taken = (s->count > 0u);
    if (taken) {
        s->count--;
    }
    eos_osal_noos_irq_restore(saved);
    return taken;
}

eos_status_t eos_osal_sem_take(eos_osal_sem_t *s, uint32_t timeout_ms)
{
    if (s == NULL) {
        return EOS_ERR_ARG;
    }
    const uint32_t start_ms = eos_osal_noos_tick_ms();
    for (;;) {
        /* Try first, check the clock second: a unit that arrives exactly at the deadline is
         * still taken, and EOS_OSAL_NO_WAIT falls out as "one try, then elapsed 0 >= 0". */
        if (sem_try_take(s)) {
            return EOS_OK;
        }
        if (timeout_ms != EOS_OSAL_WAIT_FOREVER) {
            /* Unsigned subtraction: correct even when the tick wrapped past zero meanwhile. */
            const uint32_t elapsed_ms = (uint32_t)(eos_osal_noos_tick_ms() - start_ms);
            if (elapsed_ms >= timeout_ms) {
                return EOS_ERR_TIMEOUT;
            }
        }
        eos_osal_noos_idle();
    }
}

uint32_t eos_osal_sem_count(eos_osal_sem_t *s)
{
    if (s == NULL) {
        return 0u;
    }
    const uint32_t saved = eos_osal_noos_irq_save();
    const uint32_t count = s->count;
    eos_osal_noos_irq_restore(saved);
    return count;
}

/* ---- thread ----------------------------------------------------------------------------- */

eos_status_t eos_osal_thread_create(eos_osal_thread_t *t, const eos_osal_thread_attr_t *attr,
                                    eos_osal_thread_fn_t entry, void *arg)
{
    (void)attr;
    (void)arg;
    if ((t == NULL) || (entry == NULL)) {
        return EOS_ERR_ARG;
    }
    /* There is no scheduler to run a second thread. Running `entry` here and now would look
     * like it works until the first entry function that never returns. Say no instead. */
    return EOS_ERR_UNSUPPORTED;
}

eos_status_t eos_osal_thread_join(eos_osal_thread_t *t)
{
    return (t == NULL) ? EOS_ERR_ARG : EOS_ERR_UNSUPPORTED;
}

const char *eos_osal_thread_name(const eos_osal_thread_t *t)
{
    (void)t;
    return "";
}

void eos_osal_yield(void)
{
    eos_osal_noos_idle();
}

/* ---- time ------------------------------------------------------------------------------- */

void eos_osal_sleep_ms(uint32_t ms)
{
    const uint32_t start_ms = eos_osal_noos_tick_ms();
    while ((uint32_t)(eos_osal_noos_tick_ms() - start_ms) < ms) {
        eos_osal_noos_idle();
    }
}

uint32_t eos_osal_now_ms(void)
{
    return eos_osal_noos_tick_ms();
}

/* ---- critical section ------------------------------------------------------------------- */

eos_osal_critical_t eos_osal_critical_enter(void)
{
    return eos_osal_noos_irq_save();
}

void eos_osal_critical_exit(eos_osal_critical_t state)
{
    eos_osal_noos_irq_restore(state);
}
