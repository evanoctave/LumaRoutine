/**
 * @file osal_posix.c
 * @brief POSIX (pthreads) port of the eos OSAL. Needs a hosted C library with POSIX.1-2008
 *        threads and clocks; uses nothing Linux-only and nothing macOS-only.
 */

/* Ask the C library for the POSIX.1-2008 API. The build uses -std=c11 without GNU extensions,
 * and in that mode glibc hides everything that is not ISO C unless a feature-test macro asks
 * for it. It must come before the first #include. */
#define _POSIX_C_SOURCE 200809L
/* macOS hides parts of its own headers once _POSIX_C_SOURCE is set; this asks for them back. */
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#endif

#include "eos/osal.h"

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "eos/compiler.h"

#define NS_PER_MS INT64_C(1000000)
#define NS_PER_S INT64_C(1000000000)

/* Which clock do condition-variable timeouts run on?
 *
 * pthread_cond_timedwait() takes an ABSOLUTE time, by default on CLOCK_REALTIME - the wall
 * clock, which NTP or an administrator can step forwards or backwards. A timeout computed on
 * it is wrong whenever that happens. POSIX's fix is pthread_condattr_setclock(CLOCK_MONOTONIC);
 * Linux has it, macOS does not.
 *
 *  - Where it exists we use it, and timeouts are immune to wall-clock changes.
 *  - Elsewhere the condition variable stays on CLOCK_REALTIME and wait_until() below limits
 *    the damage by re-checking a CLOCK_MONOTONIC deadline after every wake-up.
 *
 * EOS_OSAL_POSIX_FORCE_REALTIME_COND selects the fallback on any system; the test suite uses
 * it to exercise, on Linux, the path that macOS takes. */
#if !defined(EOS_OSAL_POSIX_FORCE_REALTIME_COND) && !defined(__APPLE__) && \
    defined(_POSIX_CLOCK_SELECTION) && (_POSIX_CLOCK_SELECTION > 0) && \
    defined(_POSIX_MONOTONIC_CLOCK)
#define OSAL_COND_ON_MONOTONIC 1
#define OSAL_COND_CLOCK CLOCK_MONOTONIC
#else
#define OSAL_COND_ON_MONOTONIC 0
#define OSAL_COND_CLOCK CLOCK_REALTIME
#endif

/* Stack sizes tuned for a microcontroller (a few hundred bytes) cannot run host code: host
 * stack frames are larger, libc calls such as printf() use kilobytes, and sanitizers add red
 * zones. A size hint below this floor is raised to it. */
#define OSAL_POSIX_MIN_STACK ((size_t)(64u * 1024u))

/* Lifecycle markers for eos_osal_thread::state. Deliberately not 0 and 1: an uninitialised or
 * zeroed struct then does not look like a running thread. This is a best-effort check, not a
 * guarantee - garbage memory can contain anything. */
#define OSAL_THREAD_RUNNING ((uint8_t)0x5Au)
#define OSAL_THREAD_JOINED ((uint8_t)0xA5u)

static const char k_default_thread_name[] = "eos";

/* ---- helpers ---------------------------------------------------------------------------- */

/* Translate a pthread error number into the shared status vocabulary. Only the values the
 * functions used here are documented to return are mapped; anything else means our own
 * assumptions are wrong and is reported as EOS_ERR_INTERNAL rather than guessed at. */
static eos_status_t status_from_errno(int err)
{
    switch (err) {
    case 0:
        return EOS_OK;
    case EBUSY:
        return EOS_ERR_BUSY;
    case ETIMEDOUT:
        return EOS_ERR_TIMEOUT;
    case EDEADLK: /* error-checking mutex: relock by the owner; pthread_join: self-join */
    case EPERM:   /* error-checking mutex: unlock by a thread that does not own it */
        return EOS_ERR_STATE;
    case EINVAL:
        return EOS_ERR_ARG;
    case ENOMEM:
    case EAGAIN: /* "insufficient resources" in the pthread_*_init and pthread_create pages */
        return EOS_ERR_NOMEM;
    default:
        return EOS_ERR_INTERNAL;
    }
}

/* Current value of a clock in nanoseconds. int64_t holds +/- 292 years of nanoseconds, enough
 * for CLOCK_REALTIME (counted from 1970) until the year 2262. */
static int64_t clock_now_ns(clockid_t clock)
{
    struct timespec ts;
    int rc = clock_gettime(clock, &ts);
    assert(rc == 0); /* can only fail for an invalid clock id */
    EOS_UNUSED(rc);
    return ((int64_t)ts.tv_sec * NS_PER_S) + (int64_t)ts.tv_nsec;
}

static struct timespec timespec_from_ns(int64_t ns)
{
    struct timespec ts;
    ts.tv_sec = (time_t)(ns / NS_PER_S);
    ts.tv_nsec = (long)(ns % NS_PER_S);
    return ts;
}

/* The internal locks of this file guard a handful of instructions and are only used through
 * the functions below, so failure means memory corruption or a destroyed object. assert() makes
 * that loud in debug builds; there is no sensible way to continue either way. */
static void internal_lock(pthread_mutex_t *lock)
{
    int err = pthread_mutex_lock(lock);
    assert(err == 0);
    EOS_UNUSED(err);
}

static void internal_unlock(pthread_mutex_t *lock)
{
    int err = pthread_mutex_unlock(lock);
    assert(err == 0);
    EOS_UNUSED(err);
}

/* ---- mutex ------------------------------------------------------------------------------ */

eos_status_t eos_osal_mutex_init(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    pthread_mutexattr_t attr;
    int err = pthread_mutexattr_init(&attr);
    if (err != 0) {
        return status_from_errno(err);
    }
    /* PTHREAD_MUTEX_ERRORCHECK instead of the default type: relocking by the owner returns
     * EDEADLK instead of hanging forever, and unlocking a mutex you do not own returns EPERM
     * instead of being undefined behaviour. It costs an owner check per operation, which is
     * the right trade for a host port whose job is to find bugs before they reach hardware. */
    err = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    if (err == 0) {
        err = pthread_mutex_init(&m->native, &attr);
    }
    (void)pthread_mutexattr_destroy(&attr);
    return status_from_errno(err);
}

eos_status_t eos_osal_mutex_destroy(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return status_from_errno(pthread_mutex_destroy(&m->native));
}

eos_status_t eos_osal_mutex_lock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return status_from_errno(pthread_mutex_lock(&m->native));
}

eos_status_t eos_osal_mutex_trylock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return status_from_errno(pthread_mutex_trylock(&m->native));
}

eos_status_t eos_osal_mutex_unlock(eos_osal_mutex_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    return status_from_errno(pthread_mutex_unlock(&m->native));
}

/* ---- counting semaphore ----------------------------------------------------------------- */

/* Create the condition variable on the clock chosen above. */
static int cond_init(pthread_cond_t *cond)
{
#if OSAL_COND_ON_MONOTONIC
    pthread_condattr_t attr;
    int err = pthread_condattr_init(&attr);
    if (err != 0) {
        return err;
    }
    err = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    if (err == 0) {
        err = pthread_cond_init(cond, &attr);
    }
    (void)pthread_condattr_destroy(&attr);
    return err;
#else
    return pthread_cond_init(cond, NULL);
#endif
}

eos_status_t eos_osal_sem_init(eos_osal_sem_t *s, uint32_t initial_count, uint32_t max_count)
{
    if ((s == NULL) || (max_count == 0u) || (initial_count > max_count)) {
        return EOS_ERR_ARG;
    }
    int err = pthread_mutex_init(&s->lock, NULL);
    if (err != 0) {
        return status_from_errno(err);
    }
    err = cond_init(&s->nonzero);
    if (err != 0) {
        (void)pthread_mutex_destroy(&s->lock); /* do not leak the half-built object */
        return status_from_errno(err);
    }
    s->count = initial_count;
    s->max = max_count;
    s->waiters = 0u;
    return EOS_OK;
}

eos_status_t eos_osal_sem_destroy(eos_osal_sem_t *s)
{
    if (s == NULL) {
        return EOS_ERR_ARG;
    }
    /* Destroying a condition variable that threads are blocked on is undefined behaviour in
     * POSIX, and glibc's pthread_cond_destroy() hangs instead of returning EBUSY. So the
     * waiters are counted here and the request is refused while there are any. */
    internal_lock(&s->lock);
    const uint32_t waiters = s->waiters;
    internal_unlock(&s->lock);
    if (waiters != 0u) {
        return EOS_ERR_BUSY;
    }
    const int err = pthread_cond_destroy(&s->nonzero);
    if (err != 0) {
        return status_from_errno(err);
    }
    return status_from_errno(pthread_mutex_destroy(&s->lock));
}

eos_status_t eos_osal_sem_give(eos_osal_sem_t *s)
{
    if (s == NULL) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_OK;
    internal_lock(&s->lock);
    if (s->count == s->max) {
        st = EOS_ERR_OVERFLOW;
    } else {
        s->count++;
        /* One unit became available, so one waiter is enough: signal, not broadcast. A waiter
         * woken here re-checks `count` under the lock, so it does not matter that a thread
         * arriving later can take the unit first (the woken thread simply waits again). */
        int err = pthread_cond_signal(&s->nonzero);
        assert(err == 0);
        EOS_UNUSED(err);
    }
    internal_unlock(&s->lock);
    return st;
}

/*
 * Wait, with s->lock held, until s->count > 0 or the monotonic deadline passes.
 *
 * The loop is the whole point, for three independent reasons:
 *  1. Spurious wake-ups: pthread_cond_timedwait() may return without anyone signalling.
 *  2. Stolen wake-ups: between the signal and this thread re-acquiring the lock, another
 *     thread can take the unit. Only the predicate (`count > 0`) is trusted, never the return.
 *  3. Clock choice: the deadline is kept on CLOCK_MONOTONIC and converted, each time round, to
 *     an absolute time on the clock the condition variable uses. When that clock is the wall
 *     clock and it is stepped FORWARD, the wait returns ETIMEDOUT early; the loop notices that
 *     the monotonic deadline has not passed and waits again. (A BACKWARD step during a wait
 *     still delays that one wake-up by the size of the step - the limitation of systems
 *     without pthread_condattr_setclock; see the README.)
 *
 * Returns EOS_OK with count > 0, or EOS_ERR_TIMEOUT with count == 0.
 */
static eos_status_t wait_until(eos_osal_sem_t *s, int64_t deadline_mono_ns)
{
    while (s->count == 0u) {
        const int64_t remaining_ns = deadline_mono_ns - clock_now_ns(CLOCK_MONOTONIC);
        if (remaining_ns <= 0) {
            return EOS_ERR_TIMEOUT;
        }
        const struct timespec wake_at =
            timespec_from_ns(clock_now_ns(OSAL_COND_CLOCK) + remaining_ns);
        int err = pthread_cond_timedwait(&s->nonzero, &s->lock, &wake_at);
        if ((err != 0) && (err != ETIMEDOUT)) {
            return EOS_ERR_INTERNAL;
        }
        /* ETIMEDOUT is deliberately not acted on here: the loop condition and the monotonic
         * check above decide. If a unit arrived at the last moment, the caller gets it. */
    }
    return EOS_OK;
}

static eos_status_t wait_forever(eos_osal_sem_t *s)
{
    while (s->count == 0u) {
        if (pthread_cond_wait(&s->nonzero, &s->lock) != 0) {
            return EOS_ERR_INTERNAL;
        }
    }
    return EOS_OK;
}

eos_status_t eos_osal_sem_take(eos_osal_sem_t *s, uint32_t timeout_ms)
{
    if (s == NULL) {
        return EOS_ERR_ARG;
    }
    /* Fix the deadline before taking the lock so that time spent waiting for the internal
     * lock counts against the caller's timeout instead of extending it. */
    int64_t deadline_mono_ns = 0;
    if ((timeout_ms != EOS_OSAL_NO_WAIT) && (timeout_ms != EOS_OSAL_WAIT_FOREVER)) {
        deadline_mono_ns = clock_now_ns(CLOCK_MONOTONIC) + ((int64_t)timeout_ms * NS_PER_MS);
    }

    eos_status_t st;
    internal_lock(&s->lock);
    if (timeout_ms == EOS_OSAL_NO_WAIT) {
        st = (s->count > 0u) ? EOS_OK : EOS_ERR_TIMEOUT;
    } else {
        s->waiters++; /* visible to sem_destroy while the wait has the lock released */
        st = (timeout_ms == EOS_OSAL_WAIT_FOREVER) ? wait_forever(s)
                                                   : wait_until(s, deadline_mono_ns);
        s->waiters--;
    }
    if (st == EOS_OK) {
        s->count--;
    }
    internal_unlock(&s->lock);
    return st;
}

uint32_t eos_osal_sem_count(eos_osal_sem_t *s)
{
    if (s == NULL) {
        return 0u;
    }
    internal_lock(&s->lock);
    const uint32_t count = s->count;
    internal_unlock(&s->lock);
    return count;
}

/* ---- thread ----------------------------------------------------------------------------- */

/* pthreads wants `void *(*)(void *)`; the OSAL entry type returns nothing (like a FreeRTOS
 * task function). Calling a function through a pointer of the wrong type is undefined
 * behaviour, so adapt with a real function instead of a cast. */
static void *thread_trampoline(void *context)
{
    eos_osal_thread_t *t = (eos_osal_thread_t *)context;
    t->entry(t->arg);
    return NULL;
}

/* Turn the caller's stack hint into a size pthread_attr_setstacksize() accepts everywhere:
 * at least the floor and PTHREAD_STACK_MIN, and a whole number of pages (macOS rejects sizes
 * that are not page multiples). Returns 0 when the hint is too large to round up. */
static size_t stack_size_from_hint(size_t hint)
{
    size_t size = EOS_MAX(hint, OSAL_POSIX_MIN_STACK);
    size = EOS_MAX(size, (size_t)PTHREAD_STACK_MIN);

    const long page_long = sysconf(_SC_PAGESIZE);
    const size_t page = (page_long > 0) ? (size_t)page_long : (size_t)4096u;
    if (size > (SIZE_MAX - page)) {
        return 0u;
    }
    return ((size + page - 1u) / page) * page;
}

eos_status_t eos_osal_thread_create(eos_osal_thread_t *t, const eos_osal_thread_attr_t *attr,
                                    eos_osal_thread_fn_t entry, void *arg)
{
    if ((t == NULL) || (entry == NULL)) {
        return EOS_ERR_ARG;
    }
    if ((attr != NULL) && (attr->priority > EOS_OSAL_PRIORITY_MAX)) {
        return EOS_ERR_ARG;
    }

    pthread_attr_t native_attr;
    int err = pthread_attr_init(&native_attr);
    if (err != 0) {
        return status_from_errno(err);
    }
    if ((attr != NULL) && (attr->stack_size != 0u)) {
        const size_t size = stack_size_from_hint(attr->stack_size);
        err = (size != 0u) ? pthread_attr_setstacksize(&native_attr, size) : EINVAL;
    }
    /* The priority hint is validated above and then ignored: ordinary (SCHED_OTHER) threads
     * have no priorities, and the real-time policies need privileges a test run should not
     * require. On the host, correctness must never depend on priorities anyway. */

    if (err == 0) {
        /* Fill in everything the new thread reads BEFORE creating it. pthread_create() is a
         * synchronisation point, so these plain writes are visible to the trampoline. */
        t->entry = entry;
        t->arg = arg;
        t->name = ((attr != NULL) && (attr->name != NULL)) ? attr->name : k_default_thread_name;
        t->state = OSAL_THREAD_RUNNING;
        err = pthread_create(&t->native, &native_attr, thread_trampoline, t);
        if (err != 0) {
            t->state = 0u;
        }
    }
    (void)pthread_attr_destroy(&native_attr);
    return status_from_errno(err);
}

eos_status_t eos_osal_thread_join(eos_osal_thread_t *t)
{
    if (t == NULL) {
        return EOS_ERR_ARG;
    }
    if (t->state != OSAL_THREAD_RUNNING) {
        return EOS_ERR_STATE;
    }
    /* A thread waiting for its own end waits forever. POSIX only says pthread_join() MAY
     * detect that (EDEADLK), so check here instead of relying on the C library. */
    if (pthread_equal(t->native, pthread_self()) != 0) {
        return EOS_ERR_STATE;
    }
    const int err = pthread_join(t->native, NULL);
    if (err == 0) {
        t->state = OSAL_THREAD_JOINED;
    }
    return status_from_errno(err);
}

const char *eos_osal_thread_name(const eos_osal_thread_t *t)
{
    if (t == NULL) {
        return "";
    }
    return (t->name != NULL) ? t->name : k_default_thread_name;
}

void eos_osal_yield(void)
{
    (void)sched_yield();
}

/* ---- time ------------------------------------------------------------------------------- */

void eos_osal_sleep_ms(uint32_t ms)
{
    struct timespec remaining = timespec_from_ns((int64_t)ms * NS_PER_MS);
    /* A signal handler interrupts nanosleep() with EINTR and stores the unslept time in its
     * second argument; passing the same struct for both resumes exactly where it stopped. */
    while ((nanosleep(&remaining, &remaining) != 0) && (errno == EINTR)) {
    }
}

uint32_t eos_osal_now_ms(void)
{
    /* Truncation to 32 bits is the documented wrap-around at about 49.7 days. */
    return (uint32_t)(clock_now_ns(CLOCK_MONOTONIC) / NS_PER_MS);
}

/* ---- critical section ------------------------------------------------------------------- */

/* The one piece of hidden global state in the port. A critical section is global by nature (on
 * a microcontroller it is the interrupt-enable bit of the CPU), so its host stand-in is one
 * process-wide lock. It is recursive because critical sections nest. pthread_once() creates it
 * on first use: there is no portable static initialiser for a recursive mutex. */
static pthread_once_t g_critical_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t g_critical_lock;

static void critical_init_once(void)
{
    pthread_mutexattr_t attr;
    int err = pthread_mutexattr_init(&attr);
    if (err == 0) {
        err = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        if (err == 0) {
            err = pthread_mutex_init(&g_critical_lock, &attr);
        }
        (void)pthread_mutexattr_destroy(&attr);
    }
    if (err != 0) {
        /* A critical section that silently protects nothing is worse than stopping. */
        abort();
    }
}

eos_osal_critical_t eos_osal_critical_enter(void)
{
    (void)pthread_once(&g_critical_once, critical_init_once);
    internal_lock(&g_critical_lock);
    return 0u;
}

void eos_osal_critical_exit(eos_osal_critical_t state)
{
    EOS_UNUSED(state);
    internal_unlock(&g_critical_lock);
}
