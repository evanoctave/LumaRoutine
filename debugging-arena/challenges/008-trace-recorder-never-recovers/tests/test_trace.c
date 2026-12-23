/**
 * @file test_trace.c
 * @brief Tests for the trace recorder. READ-ONLY: do not edit.
 *
 * Heap checks use memtrack: its live-block counter (everything taken must be given back),
 * its quota (stands in for the drive's 256 KiB diagnostics heap) and its fault injection
 * (make the n-th allocation fail, for every n).
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "memtrack.h"
#include "trace.h"

#define DIAG_HEAP_BYTES (256u * 1024u)

static trace_sample_t sample_at(uint32_t tick)
{
    trace_sample_t s;
    memset(&s, 0, sizeof s);
    s.tick = tick;
    s.position_error = (int32_t)(tick % 41u) - 20;
    s.iq_ma = (int16_t)((int)(tick % 2001u) - 1000);
    s.speed_rpm = (int16_t)(tick % 3000u);
    s.dc_bus_dv = 3250;
    return s;
}

/* Push `n` cycles; returns how many were accepted before the first non-OK status. */
static uint32_t push_cycles(trace_rec_t *rec, uint32_t n, trace_status_t *last)
{
    uint32_t accepted = 0;
    *last = TRACE_OK;
    while (accepted < n) {
        trace_sample_t s = sample_at(accepted);
        *last = trace_push(rec, &s);
        if (*last != TRACE_OK) {
            break;
        }
        accepted++;
    }
    return accepted;
}

static void test_capture_round_trip(void)
{
    trace_rec_t *rec = trace_create();
    trace_capture_t *capture = NULL;
    trace_status_t status;

    CHECK(rec != NULL);
    if (rec == NULL) {
        return;
    }
    CHECK(!trace_is_recording(rec));
    CHECK_EQ(TRACE_OK, trace_start(rec, 1));
    CHECK(trace_is_recording(rec));
    CHECK_EQ(5000, push_cycles(rec, 5000, &status));
    CHECK_EQ(5000, trace_sample_count(rec));
    CHECK_EQ(TRACE_OK, trace_stop(rec, &capture));
    CHECK(!trace_is_recording(rec));
    CHECK(capture != NULL);
    if (capture != NULL) {
        CHECK_EQ(5000, capture->count);
        CHECK_EQ(1, capture->decimation);
        CHECK_EQ(0, capture->samples[0].tick);
        CHECK_EQ(4999, capture->samples[4999].tick);
        CHECK_EQ(-1000, capture->iq_min_ma);
        CHECK_EQ(1000, capture->iq_max_ma);
        CHECK_EQ(0, capture->speed_min_rpm);
        CHECK_EQ(2999, capture->speed_max_rpm);
        CHECK_EQ(-20, capture->position_error_peak);
        unsigned wrong = 0;
        for (uint32_t i = 0; i < 5000; i++) {
            trace_sample_t expected = sample_at(i);
            wrong += memcmp(&expected, &capture->samples[i], sizeof expected) != 0;
        }
        CHECK_EQ(0, wrong);
    }
    trace_capture_free(capture);
    trace_destroy(rec);
}

static void test_decimation_and_state_errors(void)
{
    trace_rec_t *rec = trace_create();
    trace_capture_t *capture = (trace_capture_t *)&rec; /* must be overwritten */
    trace_sample_t s = sample_at(7);
    trace_status_t status;

    CHECK(rec != NULL);
    if (rec == NULL) {
        return;
    }
    CHECK_EQ(TRACE_ERR_STATE, trace_push(rec, &s));
    CHECK_EQ(TRACE_ERR_STATE, trace_stop(rec, &capture));
    CHECK(capture == NULL);
    CHECK_EQ(TRACE_ERR_ARG, trace_start(rec, 0));

    CHECK_EQ(TRACE_OK, trace_start(rec, 8));
    CHECK_EQ(TRACE_ERR_STATE, trace_start(rec, 8));
    CHECK_EQ(1000, push_cycles(rec, 1000, &status));
    CHECK_EQ(125, trace_sample_count(rec));
    CHECK_EQ(TRACE_OK, trace_stop(rec, &capture));
    if (capture != NULL) {
        CHECK_EQ(125, capture->count);
        CHECK_EQ(8, capture->decimation);
        CHECK_EQ(0, capture->samples[0].tick);
        CHECK_EQ(8, capture->samples[1].tick);
        CHECK_EQ(992, capture->samples[124].tick);
    }
    trace_capture_free(capture);

    /* An empty capture is legal. */
    CHECK_EQ(TRACE_OK, trace_start(rec, 1));
    CHECK_EQ(TRACE_OK, trace_stop(rec, &capture));
    CHECK(capture != NULL && capture->count == 0);
    trace_capture_free(capture);
    trace_destroy(rec);
}

static void test_normal_use_returns_all_memory(void)
{
    size_t baseline = mt_live_blocks();
    trace_rec_t *rec = trace_create();
    trace_status_t status;

    CHECK(rec != NULL);
    if (rec == NULL) {
        return;
    }
    for (uint32_t round = 0; round < 20; round++) {
        trace_capture_t *capture = NULL;
        uint32_t cycles = 100 + round * 450;
        CHECK_EQ(TRACE_OK, trace_start(rec, 1 + round % 3));
        CHECK_EQ(cycles, push_cycles(rec, cycles, &status));
        CHECK_EQ(TRACE_OK, trace_stop(rec, &capture));
        trace_capture_free(capture);
    }
    /* destroy in the middle of a capture */
    CHECK_EQ(TRACE_OK, trace_start(rec, 1));
    CHECK_EQ(3000, push_cycles(rec, 3000, &status));
    trace_destroy(rec);
    CHECK_EQ(baseline, mt_live_blocks());
}

/* The situation from the field: somebody leaves a capture running until the diagnostics heap
 * is full. That capture is lost -- by design. Everything after it must work as before. */
static void test_recorder_recovers_from_a_full_heap(void)
{
    enum { ROUNDS = 5 };
    size_t baseline_blocks = mt_live_blocks();
    uint32_t accepted[ROUNDS] = {0};
    unsigned normal_failures = 0;
    trace_status_t status;

    mt_set_quota(mt_live_bytes() + DIAG_HEAP_BYTES);
    trace_rec_t *rec = trace_create();
    CHECK(rec != NULL);
    if (rec == NULL) {
        mt_set_quota(0);
        return;
    }

    for (int round = 0; round < ROUNDS; round++) {
        /* 1. a capture that nobody stops */
        CHECK_EQ(TRACE_OK, trace_start(rec, 1));
        accepted[round] = push_cycles(rec, 200000, &status);
        CHECK_EQ(TRACE_ERR_NOMEM, status);
        CHECK(!trace_is_recording(rec));
        CHECK_EQ(round + 1, trace_abandoned(rec));

        /* 2. an ordinary 2000-sample capture afterwards */
        trace_capture_t *capture = NULL;
        CHECK_EQ(TRACE_OK, trace_start(rec, 1));
        uint32_t got = push_cycles(rec, 2000, &status);
        if (got != 2000 || trace_stop(rec, &capture) != TRACE_OK || capture == NULL ||
            capture->count != 2000) {
            normal_failures++;
        }
        trace_capture_free(capture);
    }

    int shrinking = 0;
    for (int round = 1; round < ROUNDS; round++) {
        shrinking |= accepted[round] != accepted[0];
    }
    if (shrinking || normal_failures != 0) {
        printf("    samples accepted before the heap was full, round 1..%d:", (int)ROUNDS);
        for (int round = 0; round < ROUNDS; round++) {
            printf(" %lu", (unsigned long)accepted[round]);
        }
        printf("\n    ordinary 2000-sample captures that failed afterwards: %u of %d\n",
               normal_failures, (int)ROUNDS);
    }
    CHECK(!shrinking);
    CHECK_EQ(0, normal_failures);
    CHECK(accepted[0] >= 4096); /* a 256 KiB heap holds at least this much */

    trace_destroy(rec);
    mt_set_quota(0);
    if (mt_live_blocks() != baseline_blocks) {
        printf("    after trace_destroy(): %lu block(s) / %lu byte(s) still allocated\n",
               (unsigned long)(mt_live_blocks() - baseline_blocks),
               (unsigned long)mt_live_bytes());
    }
    CHECK_EQ(baseline_blocks, mt_live_blocks());
}

/* Two 3000-sample captures on a fresh recorder. Any call may report TRACE_ERR_NOMEM; the
 * recorder must stay usable and must not lose track of memory. Returns false when not even
 * the recorder itself could be created. */
static bool two_captures(unsigned *completed)
{
    trace_rec_t *rec = trace_create();
    trace_status_t status;

    if (rec == NULL) {
        return false;
    }
    for (int n = 0; n < 2; n++) {
        trace_capture_t *capture = NULL;
        if (trace_start(rec, 1) != TRACE_OK) {
            continue;
        }
        if (push_cycles(rec, 3000, &status) != 3000) {
            CHECK_EQ(TRACE_ERR_NOMEM, status);
            CHECK(!trace_is_recording(rec));
            continue;
        }
        if (trace_stop(rec, &capture) == TRACE_OK && capture != NULL) {
            CHECK_EQ(3000, capture->count);
            CHECK_EQ(2999, capture->samples[2999].tick);
            (*completed)++;
        }
        trace_capture_free(capture);
    }
    trace_destroy(rec);
    return true;
}

static void test_every_single_allocation_failure(void)
{
    size_t baseline = mt_live_blocks();
    unsigned completed = 0;

    unsigned long before = mt_total_allocs();
    two_captures(&completed);
    unsigned long allocations = mt_total_allocs() - before;
    CHECK_EQ(2, completed);
    CHECK_EQ(baseline, mt_live_blocks());
    CHECK(allocations >= 4);

    unsigned leaking = 0;
    long first_leaking = -1;
    for (long nth = 0; nth < (long)allocations; nth++) {
        completed = 0;
        mt_fail_after(nth);
        bool created = two_captures(&completed);
        CHECK(!mt_fail_pending()); /* the failure must actually have been hit */
        mt_fail_after(-1);
        if (created) {
            CHECK(completed >= 1); /* one failed allocation costs at most one capture */
        }
        if (mt_live_blocks() != baseline) {
            leaking++;
            if (first_leaking < 0) {
                first_leaking = nth;
            }
            baseline = mt_live_blocks();
        }
    }
    if (leaking != 0) {
        printf("    %u of %lu single-failure runs left memory allocated (first: failure of "
               "allocation request %ld)\n", leaking, allocations, first_leaking + 1);
    }
    CHECK_EQ(0, leaking);
}

int main(void)
{
    RUN(test_capture_round_trip);
    RUN(test_decimation_and_state_errors);
    RUN(test_normal_use_returns_all_memory);
    RUN(test_recorder_recovers_from_a_full_heap);
    RUN(test_every_single_allocation_failure);
    return check_report();
}
