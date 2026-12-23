/**
 * @file osal_port_posix.h
 * @brief Object layouts of the POSIX (pthreads) port. Included by eos/osal.h; do not include
 *        it directly and do not touch the members.
 *
 * The structs are complete types so that the caller can own the storage (a static variable, a
 * struct member, a stack variable) and the library never has to allocate.
 */
#ifndef EOS_OSAL_PORT_POSIX_H
#define EOS_OSAL_PORT_POSIX_H

#include <pthread.h>
#include <stdint.h>

/** Mutex: a pthread mutex of type PTHREAD_MUTEX_ERRORCHECK (see osal_posix.c for why). */
struct eos_osal_mutex {
    pthread_mutex_t native;
};

/**
 * Counting semaphore built from a mutex and a condition variable.
 *
 * POSIX has `sem_t`, but macOS implements neither unnamed semaphores (`sem_init`) nor
 * `sem_timedwait`, so the portable construction is the textbook monitor: `count` protected by
 * `lock`, and `nonzero` signalled whenever `count` becomes positive.
 */
struct eos_osal_sem {
    pthread_mutex_t lock;   /**< protects count */
    pthread_cond_t nonzero; /**< signalled by give; waited on by take while count == 0 */
    uint32_t count;         /**< current value, 0 .. max */
    uint32_t max;           /**< ceiling fixed at init */
    uint32_t waiters;       /**< threads inside a blocking take; lets destroy refuse */
};

/** Thread: the pthread handle plus what the start trampoline needs. */
struct eos_osal_thread {
    pthread_t native;
    void (*entry)(void *arg); /**< user entry point */
    void *arg;                /**< user argument */
    const char *name;         /**< never NULL after a successful create */
    uint8_t state;            /**< private lifecycle marker used to reject a double join */
};

/** Critical-section token. The POSIX port needs no state; the value is always 0. */
typedef uint32_t eos_osal_critical_t;

#endif /* EOS_OSAL_PORT_POSIX_H */
