/**
 * @file drive.h
 * @brief Speed controller and supervision for the three belt motors of a conveyor line.
 *
 * One control thread calls drive_feedback() for every axis once per control tick with the
 * measured speed and motor current. The module computes the new PWM duty and watches for
 * faults. Other threads (operator panel, fieldbus, safety logic) set targets, switch axes
 * on and off and read status.
 *
 * Thread safety: all functions may be called from any thread.
 *
 * Listeners: interested modules register a callback and are told about events. A listener
 * runs synchronously in the thread that called drive_feedback(), before drive_feedback()
 * returns. Listeners are expected to react through this API - for example the safety
 * logic switches axes off with drive_enable() when it is told about an over-current.
 */
#ifndef DRIVE_H
#define DRIVE_H

#include <stdbool.h>
#include <stdint.h>

#define DRIVE_AXES                 3u
#define DRIVE_MAX_LISTENERS        4u
#define DRIVE_DUTY_MAX             1000    /**< duty is in permille                       */
#define DRIVE_CURRENT_LIMIT_MA     4000u
#define DRIVE_OVERCURRENT_SAMPLES  3u      /**< consecutive samples above the limit       */

enum {
    DRIVE_OK     =  0,
    DRIVE_E_ARG  = -1,   /**< axis out of range or NULL pointer */
    DRIVE_E_FULL = -2    /**< listener table full               */
};

typedef enum {
    DRIVE_EV_AT_SPEED = 1,   /**< speed within 2 % of the target for the first time since
                                  the target or the enable state last changed             */
    DRIVE_EV_OVERCURRENT     /**< current above the limit for DRIVE_OVERCURRENT_SAMPLES
                                  ticks; reported once until the axis is re-enabled       */
} drive_event_t;

typedef struct {
    bool     enabled;
    int32_t  target_rpm;
    int32_t  actual_rpm;   /**< last measured speed                     */
    uint32_t current_ma;   /**< last measured motor current             */
    int32_t  duty;         /**< PWM duty in permille, 0..DRIVE_DUTY_MAX */
    uint32_t faults;       /**< over-current faults since drive_init()  */
} drive_status_t;

/**
 * Event callback.
 * @param ctx   the pointer given to drive_add_listener()
 * @param axis  axis the event belongs to
 * @param ev    what happened
 * @param st    state of that axis when the event was detected (valid during the call only)
 */
typedef void (*drive_listener_fn)(void *ctx, unsigned axis, drive_event_t ev,
                                  const drive_status_t *st);

/** Reset every axis (disabled, target 0, duty 0) and forget all listeners. */
void drive_init(void);

/** Register a listener. @return DRIVE_OK, DRIVE_E_ARG or DRIVE_E_FULL. */
int drive_add_listener(drive_listener_fn fn, void *ctx);

/** Switch an axis on or off. Off forces duty 0; on clears a latched fault. */
int drive_enable(unsigned axis, bool on);

/** Set the speed target of an axis in rpm (0..3000). */
int drive_set_target(unsigned axis, int32_t rpm);

/**
 * Control tick for one axis: store the measurements, compute the new duty, detect events
 * and tell the listeners about them.
 */
int drive_feedback(unsigned axis, int32_t actual_rpm, uint32_t current_ma);

/** Copy the state of an axis into @p out. */
int drive_get_status(unsigned axis, drive_status_t *out);

#endif /* DRIVE_H */
