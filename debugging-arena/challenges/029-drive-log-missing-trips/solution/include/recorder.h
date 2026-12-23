/** @file recorder.h
 *  Black-box recorder of the drive: control samples and fault changes, drained to storage by
 *  the logger thread.
 */
#ifndef RECORDER_H
#define RECORDER_H

#include "evring.h"
#include "faults.h"

enum { REC_SAMPLE = 1, REC_FAULT = 2 };

typedef struct {
    evring_t    ring;
    uint32_t    sample_num;             /**< control thread only */
    atomic_uint dropped;                /**< records rejected because the ring was full */
    pthread_mutex_t producers;          /**< makes all pushing threads one producer at a time */
} recorder_t;

typedef void (*record_fn)(void *ctx, const record_t *rec);

void     rec_init(recorder_t *r);
/** Record one control-loop sample (control thread). @return 0, or -1 if it was dropped. */
int      rec_sample(recorder_t *r, int16_t rpm, int16_t milliamp);
/** A fault_listener_fn; register it with faults_init() and pass the recorder as ctx. */
void     rec_on_fault(void *ctx, const fault_event_t *ev);
/** Logger thread: hand up to EVRING_SLOTS pending records to @p fn. @return how many. */
size_t   rec_drain(recorder_t *r, record_fn fn, void *ctx);
unsigned rec_dropped(recorder_t *r);
bool     rec_intact(const record_t *rec);

#endif /* RECORDER_H */
