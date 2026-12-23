/**
 * @file trace.c
 * @brief Trace recorder (see trace.h).
 */
#include "trace.h"

#include <stdlib.h>
#include <string.h>

#include "memtrack.h"

struct trace_rec {
    trace_sample_t *buf; /* working buffer of the running capture; kept between captures */
    size_t capacity;     /* samples that fit in buf */
    size_t count;        /* samples stored */
    unsigned decimation;
    unsigned phase;      /* pushes since the last kept sample */
    bool recording;
    unsigned long abandoned;
};

trace_rec_t *trace_create(void)
{
    return mt_calloc(1, sizeof(trace_rec_t));
}

void trace_destroy(trace_rec_t *rec)
{
    if (rec == NULL) {
        return;
    }
    mt_free(rec->buf);
    mt_free(rec);
}

bool trace_is_recording(const trace_rec_t *rec)
{
    return rec->recording;
}

size_t trace_sample_count(const trace_rec_t *rec)
{
    return rec->recording ? rec->count : 0;
}

unsigned long trace_abandoned(const trace_rec_t *rec)
{
    return rec->abandoned;
}

trace_status_t trace_start(trace_rec_t *rec, unsigned decimation)
{
    if (decimation == 0) {
        return TRACE_ERR_ARG;
    }
    if (rec->recording) {
        return TRACE_ERR_STATE;
    }
    rec->count = 0;
    rec->phase = 0;
    rec->decimation = decimation;
    rec->recording = true;
    return TRACE_OK;
}

/* Make room for at least `samples` samples. The buffer doubles, so a capture of n samples
 * costs O(log n) reallocations however long it runs. */
static trace_status_t reserve(trace_rec_t *rec, size_t samples)
{
    if (samples <= rec->capacity) {
        return TRACE_OK;
    }
    size_t capacity = rec->capacity != 0 ? rec->capacity : TRACE_INITIAL_CAPACITY;
    while (capacity < samples) {
        capacity *= 2;
    }
    trace_sample_t *grown = mt_realloc(rec->buf, capacity * sizeof *rec->buf);
    if (grown == NULL) {
        return TRACE_ERR_NOMEM;
    }
    rec->buf = grown;
    rec->capacity = capacity;
    return TRACE_OK;
}

/* Give memory back to the diagnostics heap once a long capture is over: the event log needs
 * it more than an idle recorder does. Failing to shrink is harmless. */
static void trim_idle_buffer(trace_rec_t *rec)
{
    if (rec->capacity <= TRACE_IDLE_CAPACITY) {
        return;
    }
    trace_sample_t *smaller = mt_realloc(rec->buf, TRACE_IDLE_CAPACITY * sizeof *rec->buf);
    if (smaller != NULL) {
        rec->buf = smaller;
        rec->capacity = TRACE_IDLE_CAPACITY;
    }
}

trace_status_t trace_push(trace_rec_t *rec, const trace_sample_t *sample)
{
    if (!rec->recording) {
        return TRACE_ERR_STATE;
    }
    if (rec->phase++ % rec->decimation != 0) {
        return TRACE_OK;
    }
    if (reserve(rec, rec->count + 1) != TRACE_OK) {
        rec->recording = false;
        rec->count = 0;
        rec->abandoned++;
        return TRACE_ERR_NOMEM;
    }
    rec->buf[rec->count++] = *sample;
    return TRACE_OK;
}

static void summarise(trace_capture_t *capture)
{
    capture->iq_min_ma = capture->iq_max_ma = 0;
    capture->speed_min_rpm = capture->speed_max_rpm = 0;
    capture->position_error_peak = 0;
    for (size_t i = 0; i < capture->count; i++) {
        const trace_sample_t *s = &capture->samples[i];
        if (i == 0 || s->iq_ma < capture->iq_min_ma) {
            capture->iq_min_ma = s->iq_ma;
        }
        if (i == 0 || s->iq_ma > capture->iq_max_ma) {
            capture->iq_max_ma = s->iq_ma;
        }
        if (i == 0 || s->speed_rpm < capture->speed_min_rpm) {
            capture->speed_min_rpm = s->speed_rpm;
        }
        if (i == 0 || s->speed_rpm > capture->speed_max_rpm) {
            capture->speed_max_rpm = s->speed_rpm;
        }
        if (labs((long)s->position_error) > labs((long)capture->position_error_peak)) {
            capture->position_error_peak = s->position_error;
        }
    }
}

trace_status_t trace_stop(trace_rec_t *rec, trace_capture_t **out)
{
    *out = NULL;
    if (!rec->recording) {
        return TRACE_ERR_STATE;
    }
    rec->recording = false;

    size_t count = rec->count;
    rec->count = 0;

    /* The capture gets a block of exactly the right size; the working buffer (which may be
     * up to twice as large) stays with the recorder. */
    trace_capture_t *capture = mt_malloc(sizeof *capture + count * sizeof capture->samples[0]);
    if (capture == NULL) {
        trim_idle_buffer(rec);
        return TRACE_ERR_NOMEM;
    }
    capture->count = count;
    capture->decimation = rec->decimation;
    if (count != 0) {
        memcpy(capture->samples, rec->buf, count * sizeof capture->samples[0]);
    }
    summarise(capture);

    trim_idle_buffer(rec);
    *out = capture;
    return TRACE_OK;
}

void trace_capture_free(trace_capture_t *capture)
{
    mt_free(capture);
}
