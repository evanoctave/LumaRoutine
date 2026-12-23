/* Conveyor line controller, host build with simulated motors.
 *
 * A control thread runs a 1 kHz loop over three belt motors. Each motor is modelled as a
 * first-order lag: speed follows duty, current follows duty plus a load term. At tick
 * JAM_TICK a parcel jams belt 1: its speed collapses and its current rises above the
 * limit. The main thread prints the line state five times a second.
 *
 *   usage: conveyor [JAM_TICK]      (default 700, 0 = no jam)
 */
#include "drive.h"
#include "safety.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define RUN_TICKS       2000
#define STATUS_EVERY_MS 200

typedef struct {
    int32_t rpm_x16;       /* speed, fixed point with 4 fractional bits */
    bool    jammed;
} motor_model_t;

static atomic_bool g_done;
static unsigned    g_jam_tick = 700u;

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void *control_main(void *arg)
{
    motor_model_t motor[DRIVE_AXES] = { { 0, false }, { 0, false }, { 0, false } };

    (void)arg;
    for (unsigned tick = 1; tick <= RUN_TICKS; tick++) {
        if (g_jam_tick != 0u && tick == g_jam_tick) {
            motor[1].jammed = true;
            printf("plant:  parcel jams belt 1 at tick %u\n", tick);
        }
        for (unsigned axis = 0; axis < DRIVE_AXES; axis++) {
            drive_status_t st;
            (void)drive_get_status(axis, &st);

            /* Unloaded speed is 3 rpm per permille of duty; the motor approaches it with
             * a time constant of 16 ticks. A jammed belt does not turn at all. */
            const int32_t goal_x16 = motor[axis].jammed ? 0 : st.duty * 3 * 16;
            motor[axis].rpm_x16 += (goal_x16 - motor[axis].rpm_x16) / 16;

            uint32_t current_ma = 300u + (uint32_t)st.duty * 3u;
            if (motor[axis].jammed && st.duty > 0) {
                current_ma += 3500u;                  /* locked-rotor current */
            }
            (void)drive_feedback(axis, motor[axis].rpm_x16 / 16, current_ma);
        }
        sleep_ms(1);
    }
    atomic_store(&g_done, true);
    return NULL;
}

int main(int argc, char **argv)
{
    pthread_t control;

    if (argc > 1) {
        g_jam_tick = (unsigned)strtoul(argv[1], NULL, 10);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    drive_init();
    if (safety_init() != DRIVE_OK) {
        fprintf(stderr, "conveyor: cannot register the interlock\n");
        return 1;
    }
    for (unsigned axis = 0; axis < DRIVE_AXES; axis++) {
        (void)drive_set_target(axis, 1200 + 300 * (int32_t)axis);
        (void)drive_enable(axis, true);
    }
    if (pthread_create(&control, NULL, control_main, NULL) != 0) {
        fprintf(stderr, "conveyor: cannot start the control thread\n");
        return 1;
    }

    while (!atomic_load(&g_done)) {
        sleep_ms(STATUS_EVERY_MS);
        printf("line:  ");
        for (unsigned axis = 0; axis < DRIVE_AXES; axis++) {
            drive_status_t st;
            (void)drive_get_status(axis, &st);
            printf(" belt%u %s %4d rpm duty %4d", axis, st.enabled ? "on " : "OFF",
                   (int)st.actual_rpm, (int)st.duty);
        }
        printf("\n");
    }
    pthread_join(control, NULL);

    drive_status_t last;
    (void)drive_get_status(DRIVE_AXES - 1u, &last);
    printf("conveyor: run complete, %u interlock trip(s), belt %u %s\n",
           safety_trip_count(), DRIVE_AXES - 1u, last.enabled ? "still running" : "stopped");
    return 0;
}
