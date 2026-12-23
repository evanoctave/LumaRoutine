/* Line interlock.
 *
 * The belts feed each other: axis 0 feeds axis 1, axis 1 feeds axis 2. When a belt motor
 * trips on over-current (usually a jammed parcel) that belt must stop, and so must every
 * belt upstream of it, otherwise parcels pile up on the stopped belt. Belts downstream
 * keep running to clear the line.
 */
#include "safety.h"
#include "drive.h"

#include <stdatomic.h>
#include <stdio.h>

static atomic_uint s_trips;

static void on_drive_event(void *ctx, unsigned axis, drive_event_t ev, const drive_status_t *st)
{
    (void)ctx;

    switch (ev) {
    case DRIVE_EV_AT_SPEED:
        printf("safety: axis %u at speed (%d rpm)\n", axis, (int)st->actual_rpm);
        break;

    case DRIVE_EV_OVERCURRENT:
        printf("safety: OVERCURRENT on axis %u (%u mA) - stopping axes 0..%u\n",
               axis, (unsigned)st->current_ma, axis);
        for (unsigned a = 0; a <= axis; a++) {
            (void)drive_enable(a, false);
        }
        atomic_fetch_add(&s_trips, 1u);
        printf("safety: axes 0..%u stopped\n", axis);
        break;

    default:
        break;
    }
}

int safety_init(void)
{
    atomic_store(&s_trips, 0u);
    return drive_add_listener(on_drive_event, NULL);
}

unsigned safety_trip_count(void)
{
    return atomic_load(&s_trips);
}
