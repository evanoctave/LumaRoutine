/* Belt-motor speed control and supervision. API contract: include/drive.h. */
#include "drive.h"

#include <pthread.h>
#include <stddef.h>
#include <string.h>

#define KI_DIVISOR   8      /* integral gain 1/8: duty step = speed error / 8 per tick   */
#define MAX_STEP     40     /* slew limit, permille per tick                              */
#define AT_SPEED_PCT 2      /* "at speed" window, percent of target                       */

typedef struct {
    bool     enabled;
    int32_t  target_rpm;
    int32_t  actual_rpm;
    uint32_t current_ma;
    int32_t  duty;
    uint32_t faults;
    unsigned over_samples;      /* consecutive ticks above the current limit              */
    bool     fault_latched;
    bool     at_speed_reported;
} axis_t;

typedef struct {
    drive_listener_fn fn;
    void             *ctx;
} listener_t;

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static axis_t          s_axis[DRIVE_AXES];
static listener_t      s_listeners[DRIVE_MAX_LISTENERS];
static unsigned        s_listener_count;

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    return (v < lo) ? lo : (v > hi) ? hi : v;
}

static int32_t abs_i32(int32_t v)
{
    return (v < 0) ? -v : v;
}

static void fill_status(const axis_t *a, drive_status_t *st)
{
    st->enabled    = a->enabled;
    st->target_rpm = a->target_rpm;
    st->actual_rpm = a->actual_rpm;
    st->current_ma = a->current_ma;
    st->duty       = a->duty;
    st->faults     = a->faults;
}

/* Call every listener for every event in events[]. MUST be called WITHOUT s_lock held:
 * listeners react through the public API, which takes s_lock itself. The caller passes
 * copies (status, listener table) that it made while it still held the lock. */
static void notify_listeners(unsigned axis, const drive_event_t *events, unsigned event_count,
                             const drive_status_t *st,
                             const listener_t *listeners, unsigned listener_count)
{
    for (unsigned e = 0; e < event_count; e++) {
        for (unsigned i = 0; i < listener_count; i++) {
            listeners[i].fn(listeners[i].ctx, axis, events[e], st);
        }
    }
}

void drive_init(void)
{
    pthread_mutex_lock(&s_lock);
    memset(s_axis, 0, sizeof s_axis);
    memset(s_listeners, 0, sizeof s_listeners);
    s_listener_count = 0u;
    pthread_mutex_unlock(&s_lock);
}

int drive_add_listener(drive_listener_fn fn, void *ctx)
{
    int rc = DRIVE_OK;

    if (fn == NULL) {
        return DRIVE_E_ARG;
    }
    pthread_mutex_lock(&s_lock);
    if (s_listener_count >= DRIVE_MAX_LISTENERS) {
        rc = DRIVE_E_FULL;
    } else {
        s_listeners[s_listener_count].fn = fn;
        s_listeners[s_listener_count].ctx = ctx;
        s_listener_count++;
    }
    pthread_mutex_unlock(&s_lock);
    return rc;
}

int drive_enable(unsigned axis, bool on)
{
    if (axis >= DRIVE_AXES) {
        return DRIVE_E_ARG;
    }
    pthread_mutex_lock(&s_lock);
    axis_t *a = &s_axis[axis];
    if (on && !a->enabled) {
        a->fault_latched = false;
        a->over_samples = 0u;
    }
    if (!on) {
        a->duty = 0;
    }
    a->enabled = on;
    a->at_speed_reported = false;
    pthread_mutex_unlock(&s_lock);
    return DRIVE_OK;
}

int drive_set_target(unsigned axis, int32_t rpm)
{
    if (axis >= DRIVE_AXES || rpm < 0 || rpm > 3000) {
        return DRIVE_E_ARG;
    }
    pthread_mutex_lock(&s_lock);
    s_axis[axis].target_rpm = rpm;
    s_axis[axis].at_speed_reported = false;
    pthread_mutex_unlock(&s_lock);
    return DRIVE_OK;
}

int drive_feedback(unsigned axis, int32_t actual_rpm, uint32_t current_ma)
{
    drive_event_t  events[2];
    unsigned       event_count = 0u;
    drive_status_t snapshot;
    listener_t     listeners[DRIVE_MAX_LISTENERS];
    unsigned       listener_count;

    if (axis >= DRIVE_AXES) {
        return DRIVE_E_ARG;
    }
    pthread_mutex_lock(&s_lock);

    axis_t *a = &s_axis[axis];
    a->actual_rpm = actual_rpm;
    a->current_ma = current_ma;

    if (!a->enabled) {
        a->duty = 0;
        pthread_mutex_unlock(&s_lock);
        return DRIVE_OK;
    }

    /* Speed loop: integrate the error, slew-limited, saturating at the duty range. */
    const int32_t error = a->target_rpm - actual_rpm;
    const int32_t step  = clamp_i32(error / KI_DIVISOR, -MAX_STEP, MAX_STEP);
    a->duty = clamp_i32(a->duty + step, 0, DRIVE_DUTY_MAX);

    /* Supervision: over-current has to persist before it counts as a fault. Events are only
     * recorded here; the listeners are called after the lock has been released. */
    if (current_ma > DRIVE_CURRENT_LIMIT_MA) {
        a->over_samples++;
        if (a->over_samples >= DRIVE_OVERCURRENT_SAMPLES && !a->fault_latched) {
            a->fault_latched = true;
            a->faults++;
            events[event_count++] = DRIVE_EV_OVERCURRENT;
        }
    } else {
        a->over_samples = 0u;
    }

    if (!a->at_speed_reported && a->target_rpm > 0 &&
        abs_i32(error) * 100 <= a->target_rpm * AT_SPEED_PCT) {
        a->at_speed_reported = true;
        events[event_count++] = DRIVE_EV_AT_SPEED;
    }

    /* Copy what the listeners need while the state is still consistent. */
    fill_status(a, &snapshot);
    listener_count = s_listener_count;
    memcpy(listeners, s_listeners, sizeof listeners);

    pthread_mutex_unlock(&s_lock);

    notify_listeners(axis, events, event_count, &snapshot, listeners, listener_count);
    return DRIVE_OK;
}

int drive_get_status(unsigned axis, drive_status_t *out)
{
    if (axis >= DRIVE_AXES || out == NULL) {
        return DRIVE_E_ARG;
    }
    pthread_mutex_lock(&s_lock);
    fill_status(&s_axis[axis], out);
    pthread_mutex_unlock(&s_lock);
    return DRIVE_OK;
}
