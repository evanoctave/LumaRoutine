/* drivesim - runs the control loop, the supervisor and the logger of the conveyor drive as
 * three threads, much faster than real time, and audits the black-box log. */
#include "drive.h"

#include <stdio.h>
#include <time.h>

#define STEPS 200000u
#define POLLS 40000u

static recorder_t s_rec;
static faults_t s_faults;
static atomic_bool s_control_done, s_supervisor_done;

static struct {
    unsigned samples, faults, damaged, repeated;
    uint32_t last_sample;
    unsigned char seen[1u << 21];       /* fault transition numbers */
} audit;

static void store(void *ctx, const record_t *rec)
{
    (void)ctx;
    if (!rec_intact(rec)) {
        audit.damaged++;
    } else if (rec->type == REC_SAMPLE) {
        audit.samples++;
        audit.repeated += rec->num <= audit.last_sample;
        audit.last_sample = rec->num;
    } else {
        audit.faults++;
        if (rec->num < sizeof audit.seen) {
            audit.repeated += audit.seen[rec->num]++ != 0u;
        }
    }
}

/* stands in for waiting on the period timer */
static void wait_period(void)
{
    struct timespec ts = { 0, 30000L };
    nanosleep(&ts, NULL);
}

static void *control_thread(void *arg)
{
    drive_t d = { .faults = &s_faults, .rec = &s_rec };
    (void)arg;
    for (uint32_t i = 0; i < STEPS; i++) {
        drive_step(&d, (i / 500u) % 2u ? 3000 : 600, 900);
        if (i % 32u == 0u) {
            wait_period();
        }
    }
    atomic_store(&s_control_done, true);
    return NULL;
}

static void *supervisor_thread(void *arg)
{
    supervisor_t s = { .faults = &s_faults };
    (void)arg;
    for (uint32_t t = 0; t < POLLS; t++) {
        supervisor_poll(&s, t, (t / 7u) % 2u ? 95 : 60, (t / 200u) % 2u == 0u);
        if (t % 8u == 0u) {
            wait_period();
        }
    }
    atomic_store(&s_supervisor_done, true);
    return NULL;
}

int main(void)
{
    pthread_t control, supervisor;

    rec_init(&s_rec);
    if (faults_init(&s_faults, rec_on_fault, &s_rec) != 0 ||
        pthread_create(&control, NULL, control_thread, NULL) != 0 ||
        pthread_create(&supervisor, NULL, supervisor_thread, NULL) != 0) {
        return 2;
    }
    /* the logger runs on the main thread */
    while (!atomic_load(&s_control_done) || !atomic_load(&s_supervisor_done)) {
        (void)rec_drain(&s_rec, store, NULL);
    }
    pthread_join(control, NULL);
    pthread_join(supervisor, NULL);
    for (int i = 0; i < 4; i++) {
        (void)rec_drain(&s_rec, store, NULL);
    }

    unsigned long produced = STEPS + (unsigned long)faults_transitions(&s_faults);
    unsigned long logged = (unsigned long)audit.samples + audit.faults;
    long missing = (long)produced - (long)logged - (long)rec_dropped(&s_rec);
    printf("produced %lu records (%u fault changes)\n", produced, (unsigned)faults_transitions(&s_faults));
    printf("logged %lu, dropped because full %u, unaccounted for %ld\n", logged, rec_dropped(&s_rec), missing);
    printf("damaged %u, repeated or out of order %u\n", audit.damaged, audit.repeated);
    if (missing != 0 || audit.damaged != 0u || audit.repeated != 0u) {
        printf("BLACK BOX IS NOT TRUSTWORTHY\n");
        return 1;
    }
    printf("black box is consistent\n");
    return 0;
}
