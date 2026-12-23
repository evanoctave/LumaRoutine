/**
 * @file osal.h
 * @brief Minimal operating-system abstraction layer (OSAL): mutex, counting semaphore, thread,
 *        sleep, monotonic millisecond clock and a critical-section pair.
 *
 * Code written against this header runs unchanged on every port. Two ports ship with the
 * library:
 *
 *  - POSIX   (src/osal_posix.c)  pthreads; Linux and macOS. Used for host builds and tests.
 *  - no-OS   (src/osal_noos.c)   single-threaded super-loop plus interrupts; freestanding C11.
 *
 * docs/PORTING.md explains how each primitive maps onto FreeRTOS and Zephyr.
 *
 * ### Choosing the port
 * The object types (::eos_osal_mutex_t, ...) are small caller-owned structs whose contents
 * depend on the port, so this header includes exactly one port header. Define ONE of
 * `EOS_OSAL_PORT_POSIX` or `EOS_OSAL_PORT_NOOS` for every translation unit that includes this
 * file (the CMake targets `eos_osal` and `eos_osal_noos` do it for you). When neither is
 * defined, a hosted Unix or macOS compiler selects POSIX and a freestanding compiler
 * (`-ffreestanding`) selects no-OS.
 *
 * Every file of one program must agree on the port: the struct layouts differ.
 *
 * ### Rules that hold on every port
 *  - Objects are caller-owned and must be initialised with their `_init` function before any
 *    other use, and must not be copied or moved afterwards (the OS may hold their address).
 *  - No function allocates memory.
 *  - Timeouts are in milliseconds. ::EOS_OSAL_NO_WAIT (0) never blocks; ::EOS_OSAL_WAIT_FOREVER
 *    never times out; anything in between is the minimum wait before #EOS_ERR_TIMEOUT is
 *    returned. The scheduler can always make a wait longer. On a port that counts whole ticks
 *    (no-OS, any RTOS) it can also end up to one tick EARLY, because the first tick may be
 *    almost over when the wait starts - add one tick where a strict minimum matters.
 *  - "ISR-safe" is stated per function AND per port, because it is a property of the port.
 */
#ifndef EOS_OSAL_H
#define EOS_OSAL_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

/* ---- port selection --------------------------------------------------------------------- */
#if defined(EOS_OSAL_PORT_POSIX) && defined(EOS_OSAL_PORT_NOOS)
#error "eos/osal.h: define only one of EOS_OSAL_PORT_POSIX and EOS_OSAL_PORT_NOOS"
#endif

#if !defined(EOS_OSAL_PORT_POSIX) && !defined(EOS_OSAL_PORT_NOOS)
#if defined(__unix__) || (defined(__APPLE__) && defined(__MACH__))
#define EOS_OSAL_PORT_POSIX 1
#elif defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 0)
#define EOS_OSAL_PORT_NOOS 1
#else
#error "eos/osal.h: cannot guess the port; define EOS_OSAL_PORT_POSIX or EOS_OSAL_PORT_NOOS"
#endif
#endif

/* The port header defines struct eos_osal_mutex, struct eos_osal_sem, struct eos_osal_thread
 * and the typedef eos_osal_critical_t. Treat the struct members as private. */
#if defined(EOS_OSAL_PORT_POSIX)
#include "eos/osal_port_posix.h"
#else
#include "eos/osal_port_noos.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---- timeouts --------------------------------------------------------------------------- */

/** Timeout value: do not block at all. */
#define EOS_OSAL_NO_WAIT ((uint32_t)0u)

/** Timeout value: block until the operation can complete. */
#define EOS_OSAL_WAIT_FOREVER ((uint32_t)0xFFFFFFFFu)

/** Longest finite timeout in milliseconds (about 49.7 days). */
#define EOS_OSAL_TIMEOUT_MAX_MS ((uint32_t)0xFFFFFFFEu)

/* ---- mutex ------------------------------------------------------------------------------ */

/**
 * Mutual-exclusion lock. Not recursive: locking a mutex you already hold is a programming
 * error that both shipped ports detect and report as #EOS_ERR_STATE instead of deadlocking.
 */
typedef struct eos_osal_mutex eos_osal_mutex_t;

/**
 * @brief Initialise a mutex in the unlocked state.
 * @param m mutex storage owned by the caller.
 * @retval EOS_OK        ready to use.
 * @retval EOS_ERR_ARG   @p m is NULL.
 * @retval EOS_ERR_NOMEM the OS could not create the mutex (POSIX port only).
 * @note O(1). Never blocks. Not ISR-safe. Must not race with any other use of @p m.
 */
eos_status_t eos_osal_mutex_init(eos_osal_mutex_t *m);

/**
 * @brief Release the resources of a mutex. It must be unlocked and no thread may use it again.
 * @retval EOS_OK       destroyed.
 * @retval EOS_ERR_ARG  @p m is NULL.
 * @retval EOS_ERR_BUSY the mutex is still locked (detected when the port can).
 * @note O(1). Never blocks. Not ISR-safe.
 */
eos_status_t eos_osal_mutex_destroy(eos_osal_mutex_t *m);

/**
 * @brief Lock a mutex, waiting as long as necessary.
 * @retval EOS_OK        the caller now owns the mutex.
 * @retval EOS_ERR_ARG   @p m is NULL.
 * @retval EOS_ERR_STATE the caller already owns the mutex (a self-deadlock was prevented).
 * @note May block without bound. Not ISR-safe on an RTOS or on POSIX.
 * @note no-OS port: locking masks interrupts until the matching unlock, so the protected
 *       section must be short and must not call a blocking function.
 */
eos_status_t eos_osal_mutex_lock(eos_osal_mutex_t *m);

/**
 * @brief Lock a mutex only if that is possible without waiting.
 * @retval EOS_OK       the caller now owns the mutex.
 * @retval EOS_ERR_BUSY somebody (possibly the caller) holds it; nothing changed.
 * @retval EOS_ERR_ARG  @p m is NULL.
 * @note O(1). Never blocks. Not ISR-safe on an RTOS or on POSIX.
 */
eos_status_t eos_osal_mutex_trylock(eos_osal_mutex_t *m);

/**
 * @brief Unlock a mutex owned by the caller.
 * @retval EOS_OK        released; one waiter (if any) may now take it.
 * @retval EOS_ERR_ARG   @p m is NULL.
 * @retval EOS_ERR_STATE the caller does not own the mutex.
 * @note O(1). Never blocks. Not ISR-safe on an RTOS or on POSIX. Release mutexes in the reverse
 *       order of locking (the no-OS port depends on it to restore the interrupt mask correctly).
 */
eos_status_t eos_osal_mutex_unlock(eos_osal_mutex_t *m);

/* ---- counting semaphore ----------------------------------------------------------------- */

/**
 * Counting semaphore: an integer in [0, max]. `give` adds one, `take` waits until the value is
 * positive and subtracts one. With max == 1 it is a binary semaphore.
 */
typedef struct eos_osal_sem eos_osal_sem_t;

/**
 * @brief Initialise a semaphore.
 * @param s             semaphore storage owned by the caller.
 * @param initial_count starting value, 0 .. @p max_count.
 * @param max_count     ceiling of the value, at least 1.
 * @retval EOS_OK        ready to use.
 * @retval EOS_ERR_ARG   @p s is NULL, @p max_count is 0 or @p initial_count > @p max_count.
 * @retval EOS_ERR_NOMEM the OS could not create the object (POSIX port only).
 * @note O(1). Never blocks. Not ISR-safe. Must not race with any other use of @p s.
 */
eos_status_t eos_osal_sem_init(eos_osal_sem_t *s, uint32_t initial_count, uint32_t max_count);

/**
 * @brief Release the resources of a semaphore. No thread may be waiting on it or use it again.
 * @retval EOS_OK       destroyed.
 * @retval EOS_ERR_ARG  @p s is NULL.
 * @retval EOS_ERR_BUSY a thread is blocked in eos_osal_sem_take(); the semaphore stays usable
 *                      (POSIX port; the no-OS port has no other thread that could wait).
 * @note O(1). Never blocks. Not ISR-safe.
 */
eos_status_t eos_osal_sem_destroy(eos_osal_sem_t *s);

/**
 * @brief Add one to the semaphore and wake one waiter, if any.
 * @retval EOS_OK           the value was incremented.
 * @retval EOS_ERR_ARG      @p s is NULL.
 * @retval EOS_ERR_OVERFLOW the value is already @c max_count; nothing changed.
 * @note O(1). Never blocks for long (POSIX: a short internal lock).
 * @note ISR-safe on the no-OS port. NOT async-signal-safe on the POSIX port. An RTOS port must
 *       route interrupt callers to the kernel's "FromISR" variant (see docs/PORTING.md).
 */
eos_status_t eos_osal_sem_give(eos_osal_sem_t *s);

/**
 * @brief Take one from the semaphore, waiting up to @p timeout_ms for it to become positive.
 * @param s          semaphore.
 * @param timeout_ms ::EOS_OSAL_NO_WAIT, ::EOS_OSAL_WAIT_FOREVER or a time in milliseconds.
 * @retval EOS_OK          the value was decremented.
 * @retval EOS_ERR_TIMEOUT the value stayed 0 for the whole timeout (immediately for NO_WAIT).
 * @retval EOS_ERR_ARG     @p s is NULL.
 * @note Blocks up to the timeout. With ::EOS_OSAL_NO_WAIT it is O(1), never blocks, and is
 *       ISR-safe on the no-OS port. Any other timeout must not be used from an interrupt.
 * @note no-OS port: "waiting" is polling. The caller spins, calling the idle hook, until an
 *       interrupt handler gives the semaphore or the tick count reaches the deadline. Do not
 *       wait while holding a mutex or inside a critical section: interrupts are masked there,
 *       so neither the giver nor the tick can run.
 */
eos_status_t eos_osal_sem_take(eos_osal_sem_t *s, uint32_t timeout_ms);

/**
 * @brief Current value of the semaphore (a snapshot: it may change before the caller uses it).
 * @return the value, or 0 when @p s is NULL.
 * @note O(1). Intended for tests and diagnostics, not for deciding whether `take` will block.
 */
uint32_t eos_osal_sem_count(eos_osal_sem_t *s);

/* ---- thread ----------------------------------------------------------------------------- */

/** Thread handle. Must stay alive, at the same address, until eos_osal_thread_join() returns. */
typedef struct eos_osal_thread eos_osal_thread_t;

/** Thread entry point. Returning from it ends the thread. */
typedef void (*eos_osal_thread_fn_t)(void *arg);

/** Lowest and highest value of eos_osal_thread_attr_t::priority. */
#define EOS_OSAL_PRIORITY_MIN ((uint8_t)0u)
#define EOS_OSAL_PRIORITY_MAX ((uint8_t)31u)
/** Priority used when no attributes are given. */
#define EOS_OSAL_PRIORITY_DEFAULT ((uint8_t)8u)

/**
 * Creation attributes. Everything here is a *hint*: a port applies what its OS supports and
 * documents what it ignores (the POSIX port stores the name, applies the stack size with a
 * host-safe minimum, and ignores the priority).
 */
typedef struct eos_osal_thread_attr {
    const char *name;  /**< Text for debuggers; must outlive the thread. NULL means "eos". */
    size_t stack_size; /**< Stack size in bytes; 0 selects the port default. */
    uint8_t priority;  /**< ::EOS_OSAL_PRIORITY_MIN (least urgent) .. ::EOS_OSAL_PRIORITY_MAX. */
} eos_osal_thread_attr_t;

/**
 * @brief Start a thread that runs `entry(arg)`.
 * @param t     thread storage owned by the caller (see ::eos_osal_thread_t for its lifetime).
 * @param attr  hints, or NULL for the defaults.
 * @param entry function the thread executes; must not be NULL.
 * @param arg   passed to @p entry unchanged; whatever it points to must outlive its use.
 * @retval EOS_OK              the thread is running (it may already have finished).
 * @retval EOS_ERR_ARG         @p t or @p entry is NULL, the priority is out of range or the OS
 *                             rejected the stack size.
 * @retval EOS_ERR_NOMEM       the OS has no resources for another thread.
 * @retval EOS_ERR_UNSUPPORTED the port has no threads (no-OS port).
 * @note Not ISR-safe. Every successfully created thread must be joined exactly once.
 */
eos_status_t eos_osal_thread_create(eos_osal_thread_t *t, const eos_osal_thread_attr_t *attr,
                                    eos_osal_thread_fn_t entry, void *arg);

/**
 * @brief Wait until a thread's entry function has returned, then release the thread.
 * @retval EOS_OK              the thread has ended; @p t may be reused or discarded.
 * @retval EOS_ERR_ARG         @p t is NULL.
 * @retval EOS_ERR_STATE       @p t is not a running thread (never created, already joined) or a
 *                             thread tried to join itself.
 * @retval EOS_ERR_UNSUPPORTED the port has no threads (no-OS port).
 * @note Blocks without bound. Not ISR-safe. Only one thread may join a given thread.
 */
eos_status_t eos_osal_thread_join(eos_osal_thread_t *t);

/**
 * @brief Name given at creation.
 * @return the name, "eos" when none was given, or "" when @p t is NULL.
 * @note Valid between a successful create and the end of join. O(1).
 */
const char *eos_osal_thread_name(const eos_osal_thread_t *t);

/**
 * @brief Give other ready threads a chance to run (no-OS port: call the idle hook once).
 * @note Never sleeps. Not ISR-safe.
 */
void eos_osal_yield(void);

/* ---- time ------------------------------------------------------------------------------- */

/**
 * @brief Suspend the caller for @p ms milliseconds.
 *
 * POSIX port: at least @p ms. Tick-counting ports: between (@p ms - 1 tick) and @p ms plus
 * scheduling delay, for the reason given under "Rules that hold on every port".
 *
 * @note Blocks. Not ISR-safe. The no-OS port polls the tick and calls the idle hook meanwhile.
 */
void eos_osal_sleep_ms(uint32_t ms);

/**
 * @brief Milliseconds on a monotonic clock: it never goes backwards and is unaffected by
 *        changes to the wall clock.
 *
 * The epoch is arbitrary and the 32-bit value wraps to 0 after about 49.7 days. Never compare
 * two readings with `<`; subtract them. Unsigned subtraction is correct across the wrap as
 * long as the real interval is shorter than 49.7 days - see eos_osal_elapsed_ms().
 *
 * @note O(1). Never blocks. ISR-safe on the no-OS port if the tick hook is.
 */
uint32_t eos_osal_now_ms(void);

/**
 * @brief Milliseconds elapsed since an earlier eos_osal_now_ms() reading; correct across the
 *        32-bit wrap for intervals below 2^32 ms.
 */
static inline uint32_t eos_osal_elapsed_ms(uint32_t since_ms)
{
    /* Unsigned arithmetic is modulo 2^32, so (now - since) is the true distance even when
     * `now` has wrapped past zero and is numerically smaller than `since`. */
    return (uint32_t)(eos_osal_now_ms() - since_ms);
}

/* ---- critical section ------------------------------------------------------------------- */

/**
 * @brief Enter the global critical section and return a token for eos_osal_critical_exit().
 *
 * Between enter and exit no other context can be inside a critical section. Sections nest:
 * always pass each token back in reverse order.
 *
 * What "critical" means depends on the port, and code must only rely on the weakest meaning:
 *  - no-OS / RTOS: interrupts are masked, so nothing else runs at all. Keep it to a few
 *    instructions - interrupt latency grows by the length of the section.
 *  - POSIX: a process-wide recursive lock. Other threads keep running; they are only kept out
 *    of *their* critical sections. Data is protected only if every access to it is inside one.
 *
 * @note O(1). Never call a blocking function inside a critical section.
 * @note ISR-safe on the no-OS port. Not async-signal-safe on the POSIX port.
 */
eos_osal_critical_t eos_osal_critical_enter(void);

/**
 * @brief Leave the critical section entered by the call that returned @p state.
 * @param state token from the matching eos_osal_critical_enter().
 */
void eos_osal_critical_exit(eos_osal_critical_t state);

#ifdef __cplusplus
}
#endif

#endif /* EOS_OSAL_H */
