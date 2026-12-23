/* Black-box recorder under the drive's threading: a control thread that records samples and
 * now and then trips a fault, a supervisor thread that trips faults, a logger that drains.
 * Every record is either delivered exactly once, intact, or counted as dropped.
 * Do not edit: `make test` must pass with this file unchanged. */
#include "recorder.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define SAMPLES   150000u
#define TOGGLES   100000u
#define MAX_FAULT (2u * TOGGLES + 16u)

static recorder_t rec;
static faults_t faults;
static atomic_bool control_done, supervisor_done;
static atomic_int gate;
static atomic_ulong offered, delivered;
static unsigned n_samples, n_faults, accepted;
static uint32_t last_sample;
static unsigned char seen_fault[MAX_FAULT];
static unsigned char sample_accepted[SAMPLES + 1u];     /* written by control, read after join */
static unsigned char sample_seen[SAMPLES + 1u];

static void fail(const char *what, unsigned long v)
{
    printf("  FAIL: %s (%lu)\n", what, v);
    fflush(stdout);
    _Exit(1);
}

/* Keep the producers from running far ahead of the logger, so that the ring is rarely full.
 * Relaxed and bounded: this must not synchronise the threads or be able to hang. */
static void pace(void)
{
    atomic_fetch_add_explicit(&offered, 1u, memory_order_relaxed);
    for (unsigned spin = 0; spin < 200u; spin++) {
        unsigned long out = atomic_load_explicit(&offered, memory_order_relaxed);
        unsigned long in = atomic_load_explicit(&delivered, memory_order_relaxed) + rec_dropped(&rec);
        if (out < in + EVRING_SLOTS / 2u) {
            return;
        }
        sched_yield();
    }
}

static void check(void *ctx, const record_t *r)
{
    (void)ctx;
    atomic_fetch_add_explicit(&delivered, 1u, memory_order_relaxed);
    if (!rec_intact(r)) {
        fail("damaged record delivered, number", r->num);
    }
    if (r->type == REC_SAMPLE) {
        if (r->num == 0u || r->num > SAMPLES || r->num <= last_sample) {
            fail("sample repeated or out of order, number", r->num);
        }
        if (r->a != (int16_t)(r->num % 1000u) || r->b != (int16_t)(r->num % 77u)) {
            fail("sample has wrong contents, number", r->num);
        }
        last_sample = r->num;
        sample_seen[r->num] = 1u;
        n_samples++;
    } else if (r->type == REC_FAULT) {
        if (r->num == 0u || r->num >= MAX_FAULT || seen_fault[r->num]++ != 0u) {
            fail("fault record repeated or invented, number", r->num);
        }
        n_faults++;
    } else {
        fail("record of unknown type", r->type);
    }
}

static void wait_for_both(void)
{
    atomic_fetch_add(&gate, 1);
    while (atomic_load(&gate) < 2) { }
}

static void *control(void *arg)
{
    (void)arg;
    wait_for_both();
    for (uint32_t i = 1u; i <= SAMPLES; i++) {
        pace();
        if (rec_sample(&rec, (int16_t)(i % 1000u), (int16_t)(i % 77u)) == 0) {
            sample_accepted[i] = 1u;
            accepted++;
        }
        if (i % 100u == 0u) {                           /* an overcurrent trip */
            (void)faults_set(&faults, FAULT_OVERCURRENT, (i / 100u) % 2u != 0u);
        }
    }
    atomic_store(&control_done, true);
    return NULL;
}

static void *supervisor(void *arg)
{
    (void)arg;
    wait_for_both();
    for (uint32_t i = 0; i < TOGGLES; i++) {
        pace();
        (void)faults_set(&faults, (i % 2u) ? FAULT_OVERTEMP : FAULT_LINK_LOST, (i / 2u) % 2u == 0u);
    }
    atomic_store(&supervisor_done, true);
    return NULL;
}

static void test_single_thread(void)
{
    printf("test_single_thread\n");
    rec_init(&rec);
    if (faults_init(&faults, rec_on_fault, &rec) != 0) {
        fail("faults_init", 0);
    }
    for (uint32_t i = 1u; i <= EVRING_SLOTS; i++) {
        if (rec_sample(&rec, (int16_t)(i % 1000u), (int16_t)(i % 77u)) != 0) {
            fail("ring full too early at sample", i);
        }
    }
    if (!faults_set(&faults, FAULT_OVERTEMP, true) || rec_dropped(&rec) != 1u) {
        fail("a record for a full ring must be counted as dropped; dropped", rec_dropped(&rec));
    }
    while (rec_drain(&rec, check, NULL) != 0u) { }
    if (n_samples != EVRING_SLOTS || n_faults != 0u) {
        fail("wrong number of records drained", n_samples);
    }
}

int main(void)
{
    pthread_t a, b;

    alarm(25);
    setvbuf(stdout, NULL, _IOLBF, 0);
    test_single_thread();

    printf("test_control_and_supervisor\n");
    n_samples = n_faults = 0u;
    atomic_store(&offered, 0u);
    atomic_store(&delivered, 0u);
    last_sample = 0u;
    rec_init(&rec);
    if (faults_init(&faults, rec_on_fault, &rec) != 0 ||
        pthread_create(&a, NULL, control, NULL) != 0 || pthread_create(&b, NULL, supervisor, NULL) != 0) {
        fail("setup", 0);
    }
    while (!atomic_load(&control_done) || !atomic_load(&supervisor_done)) {
        (void)rec_drain(&rec, check, NULL);
    }
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    for (int i = 0; i < 4; i++) {
        (void)rec_drain(&rec, check, NULL);
    }

    for (uint32_t i = 1u; i <= SAMPLES; i++) {
        if (sample_accepted[i] && !sample_seen[i]) {
            fail("rec_sample accepted a sample that never reached the logger, number", i);
        }
    }
    unsigned long produced = SAMPLES + (unsigned long)faults_transitions(&faults);
    unsigned long accounted = (unsigned long)n_samples + n_faults + rec_dropped(&rec);
    if (produced != accounted) {
        fail("records neither logged nor counted as dropped", produced - accounted);
    }
    printf("all checks passed (%u samples, %u fault changes, %u dropped)\n",
           n_samples, n_faults, rec_dropped(&rec));
    return 0;
}
