/**
 * @file osal_port_noos.h
 * @brief Object layouts and platform hooks of the no-OS port (one main loop plus interrupt
 *        handlers). Included by eos/osal.h; do not include it directly.
 *
 * The port itself is hardware-independent. Four functions connect it to the machine, and the
 * application must define all of them (a missing one is a link error, which is the intent):
 *
 * | Hook                          | Typical Cortex-M implementation                         |
 * |-------------------------------|---------------------------------------------------------|
 * | eos_osal_noos_irq_save()      | read PRIMASK, then mask interrupts; return the old value |
 * | eos_osal_noos_irq_restore()   | write the saved value back to PRIMASK                    |
 * | eos_osal_noos_tick_ms()       | a counter incremented by a 1 kHz timer interrupt         |
 * | eos_osal_noos_idle()          | `wfi` (sleep until the next interrupt), or nothing       |
 *
 * See docs/PORTING.md for a worked example and the pitfalls of each hook.
 */
#ifndef EOS_OSAL_PORT_NOOS_H
#define EOS_OSAL_PORT_NOOS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Mask interrupts and return the previous interrupt state.
 *
 * Must be callable with interrupts already masked (nesting) and from interrupt handlers. The
 * returned value is opaque to the port: it is only ever passed to eos_osal_noos_irq_restore().
 */
uint32_t eos_osal_noos_irq_save(void);

/**
 * @brief Restore the interrupt state returned by the matching eos_osal_noos_irq_save().
 *
 * "Restore", not "enable": after a nested save the saved state is "masked", and restoring it
 * must leave interrupts masked.
 */
void eos_osal_noos_irq_restore(uint32_t state);

/**
 * @brief Free-running millisecond counter that wraps from 0xFFFFFFFF to 0.
 *
 * It must advance while the main loop is busy (so it is normally incremented by a timer
 * interrupt) and reading it must be atomic with respect to that interrupt.
 */
uint32_t eos_osal_noos_tick_ms(void);

/**
 * @brief Called repeatedly while the port waits (semaphore take, sleep) and once per yield.
 *
 * Always called with interrupts in the state the application left them (normally enabled).
 * May do nothing, may sleep the CPU until the next interrupt, may feed a watchdog.
 */
void eos_osal_noos_idle(void);

#ifdef __cplusplus
}
#endif

/**
 * Mutex: with one thread there is nobody to wait for, so the only thing a lock can protect
 * against is an interrupt handler. Locking therefore masks interrupts and unlocking restores
 * them; `locked` exists to catch a double lock or a stray unlock.
 */
struct eos_osal_mutex {
    uint32_t saved_irq; /**< interrupt state to restore at unlock; valid while locked */
    bool locked;
};

/** Counting semaphore: a counter only ever touched with interrupts masked; take polls it. */
struct eos_osal_sem {
    uint32_t count; /**< current value, 0 .. max */
    uint32_t max;   /**< ceiling fixed at init */
};

/** The no-OS port has no threads; the type exists only so that shared code compiles. */
struct eos_osal_thread {
    uint8_t unused;
};

/** Critical-section token: the interrupt state returned by eos_osal_noos_irq_save(). */
typedef uint32_t eos_osal_critical_t;

#endif /* EOS_OSAL_PORT_NOOS_H */
