/**
 * @file trace.h
 * @brief Trace recorder of the servo drive: the "scope" behind the commissioning tool.
 *
 * While a capture is running, the current-loop task pushes one sample per control cycle. The
 * recorder keeps every N-th sample (N = decimation) in a buffer that grows as needed. When
 * the capture is stopped the samples are handed over as one block, together with a few
 * statistics, and the recorder is ready for the next capture.
 *
 * All memory comes from the drive's diagnostics heap (256 KiB, shared with the event log).
 * Running out of it is an expected situation, not a fault: the capture in progress is
 * abandoned, trace_push() reports TRACE_ERR_NOMEM once, and the recorder goes back to idle.
 */
#ifndef DRIVE_TRACE_H
#define DRIVE_TRACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** One recorded control cycle (16 bytes). */
typedef struct trace_sample {
    uint32_t tick;          /**< control-cycle counter */
    int32_t position_error; /**< encoder counts */
    int16_t iq_ma;          /**< torque-producing current, mA */
    int16_t speed_rpm;
    uint16_t dc_bus_dv;     /**< DC bus voltage, 0.1 V */
    uint16_t flags;
} trace_sample_t;

/** A finished capture. One heap block; release it with trace_capture_free(). */
typedef struct trace_capture {
    size_t count;        /**< number of samples */
    unsigned decimation; /**< every decimation-th pushed sample was kept */
    int16_t iq_min_ma;
    int16_t iq_max_ma;
    int16_t speed_min_rpm;
    int16_t speed_max_rpm;
    int32_t position_error_peak; /**< largest magnitude */
    trace_sample_t samples[];
} trace_capture_t;

typedef enum {
    TRACE_OK = 0,
    TRACE_ERR_STATE, /**< start while recording, or push/stop while idle */
    TRACE_ERR_ARG,
    TRACE_ERR_NOMEM  /**< diagnostics heap exhausted; the capture was abandoned */
} trace_status_t;

typedef struct trace_rec trace_rec_t;

/** Capacity (in samples) of the first buffer of a capture, and of the buffer the recorder
 *  keeps between captures. */
#define TRACE_INITIAL_CAPACITY 256u
#define TRACE_IDLE_CAPACITY 1024u

/** Create an idle recorder. NULL when the heap is exhausted. */
trace_rec_t *trace_create(void);

/** Destroy a recorder, abandoning a running capture. trace_destroy(NULL) does nothing. */
void trace_destroy(trace_rec_t *rec);

/** Begin a capture. @p decimation >= 1. */
trace_status_t trace_start(trace_rec_t *rec, unsigned decimation);

/**
 * Offer one control cycle to the running capture.
 * @return TRACE_OK (kept or decimated away), TRACE_ERR_STATE when idle, or TRACE_ERR_NOMEM
 *         when the buffer could not grow: the capture is abandoned and the recorder is idle
 *         again, ready for trace_start().
 */
trace_status_t trace_push(trace_rec_t *rec, const trace_sample_t *sample);

/**
 * End the capture and hand its samples over.
 * @param out receives the capture (caller frees it with trace_capture_free()) on TRACE_OK,
 *            NULL otherwise. On TRACE_ERR_NOMEM the samples are lost; the recorder is idle.
 */
trace_status_t trace_stop(trace_rec_t *rec, trace_capture_t **out);

/** Release a capture. trace_capture_free(NULL) does nothing. */
void trace_capture_free(trace_capture_t *capture);

bool trace_is_recording(const trace_rec_t *rec);

/** Samples kept so far in the running capture (0 when idle). */
size_t trace_sample_count(const trace_rec_t *rec);

/** Captures abandoned for lack of memory since trace_create(). */
unsigned long trace_abandoned(const trace_rec_t *rec);

#endif /* DRIVE_TRACE_H */
