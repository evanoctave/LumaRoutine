/*
 * error_demo - the eos error-handling conventions in one small program.
 *
 * session_start() needs three resources: exclusive use of a bus, a sample buffer and a log
 * channel. Any of the three can fail. The function must then give back exactly what it already
 * holds, in reverse order, and report *which* step failed - the "goto cleanup" pattern.
 *
 * The three resources are simulated (a flag each, plus a knob that makes a chosen step fail) so
 * that the program can walk through every failure path and prove that nothing leaks.
 *
 * Hosted example (prints with stdio). Build and run:  make && ./build/error_demo
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "eos/error.h"

/* ---- simulated resources ---------------------------------------------------------------- */

enum { STEP_NONE = 0, STEP_BUS = 1, STEP_BUFFER = 2, STEP_LOG = 3 };

static struct {
    int fail_step;    /* which acquisition fails (STEP_NONE: all succeed) */
    bool bus_claimed;
    bool buffer_taken;
    bool log_open;
} g_sim;

static uint8_t g_sample_buffer[64];

static eos_status_t bus_claim(eos_error_trace_t *trace, uint32_t bus_id)
{
    /* The lowest layer is where the most specific context is known: note it here. */
    EOS_CHECK_CTX(trace, g_sim.fail_step != STEP_BUS, EOS_ERR_BUSY, bus_id);
    g_sim.bus_claimed = true;
    printf("    + bus %lu claimed\n", (unsigned long)bus_id);
    return EOS_OK;
}

static void bus_release(void)
{
    g_sim.bus_claimed = false;
    printf("    - bus released\n");
}

static eos_status_t buffer_take(eos_error_trace_t *trace, uint8_t **out, size_t size)
{
    EOS_REQUIRE_NOT_NULL(out);
    EOS_CHECK_CTX(trace, size <= sizeof g_sample_buffer, EOS_ERR_RANGE, size);
    EOS_CHECK_CTX(trace, g_sim.fail_step != STEP_BUFFER, EOS_ERR_NOMEM, size);
    g_sim.buffer_taken = true;
    *out = g_sample_buffer;
    printf("    + buffer of %zu bytes taken\n", size);
    return EOS_OK;
}

static void buffer_give(void)
{
    g_sim.buffer_taken = false;
    printf("    - buffer given back\n");
}

static eos_status_t log_open(eos_error_trace_t *trace, uint32_t channel)
{
    EOS_CHECK_CTX(trace, g_sim.fail_step != STEP_LOG, EOS_ERR_IO, channel);
    g_sim.log_open = true;
    printf("    + log channel %lu opened\n", (unsigned long)channel);
    return EOS_OK;
}

static void log_close(void)
{
    g_sim.log_open = false;
    printf("    - log closed\n");
}

/* ---- the function this example is about ------------------------------------------------- */

typedef struct session {
    uint8_t *samples;
    size_t sample_capacity;
    bool active;
} session_t;

/*
 * Acquire three resources or none. On success the session owns all three until session_stop();
 * on failure everything acquired so far has been released and *session is unchanged.
 *
 * Shape of the pattern:
 *   - one status variable, one exit path per "how much do I hold" level;
 *   - each acquisition jumps to the label that releases everything acquired *before* it;
 *   - the labels are in reverse order of acquisition and fall through into each other.
 */
static eos_status_t session_start(session_t *session, eos_error_trace_t *trace, size_t samples)
{
    eos_status_t st;
    uint8_t *buffer = NULL;

    EOS_REQUIRE_NOT_NULL(session); /* nothing held yet: a plain early return is fine */
    EOS_REQUIRE(samples > 0u);

    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, bus_claim(trace, 1u), STEP_BUS), fail);
    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, buffer_take(trace, &buffer, samples), STEP_BUFFER),
                 fail_release_bus);
    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, log_open(trace, 3u), STEP_LOG), fail_give_buffer);

    /* Commit: only now, when nothing can fail any more, is the caller's object modified. */
    session->samples = buffer;
    session->sample_capacity = samples;
    session->active = true;
    return EOS_OK;

fail_give_buffer:
    buffer_give();
fail_release_bus:
    bus_release();
fail:
    return st;
}

static void session_stop(session_t *session)
{
    /* An internal contract, not a runtime condition: stopping a session that is not running is
     * a bug in the caller, so it is asserted rather than reported. */
    EOS_PRECONDITION((session != NULL) && session->active);
    log_close();
    buffer_give();
    bus_release();
    session->active = false;
}

/* ---- driver ----------------------------------------------------------------------------- */

static void print_trace(const eos_error_trace_t *trace)
{
    char line[EOS_ERROR_FORMAT_SIZE];

    printf("    trace: %zu record(s) kept of %lu noted\n", eos_error_trace_count(trace),
           (unsigned long)eos_error_trace_total(trace));
    for (size_t i = 0u; i < eos_error_trace_count(trace); i++) {
        eos_error_record_t rec;
        if ((eos_error_trace_get(trace, i, &rec) == EOS_OK) &&
            (eos_error_format(&rec, line, sizeof line) == EOS_OK)) {
            printf("      [%zu] %s\n", i, line);
        }
    }
}

static bool anything_leaked(void)
{
    return g_sim.bus_claimed || g_sim.buffer_taken || g_sim.log_open;
}

int main(void)
{
    static const char *const step_names[] = {"none", "bus", "buffer", "log"};
    eos_error_record_t storage[4];
    eos_error_trace_t trace;
    int exit_code = 0;

    if (eos_error_trace_init(&trace, storage, EOS_ARRAY_LEN(storage)) != EOS_OK) {
        return 1;
    }

    for (int fail_step = STEP_NONE; fail_step <= STEP_LOG; fail_step++) {
        session_t session = {0};

        printf("failing step: %s\n", step_names[fail_step]);
        g_sim.fail_step = fail_step;
        (void)eos_error_trace_clear(&trace);

        eos_status_t st = session_start(&session, &trace, 32u);
        printf("    session_start -> %s (%s)\n", eos_status_name(st), eos_status_str(st));
        print_trace(&trace);

        if (st == EOS_OK) {
            session_stop(&session);
        }
        if (anything_leaked() || ((st == EOS_OK) != (fail_step == STEP_NONE))) {
            printf("    BUG: resource leaked or wrong result\n");
            exit_code = 1;
        }
    }

    printf("bad argument: 1000 samples do not fit the buffer\n");
    g_sim.fail_step = STEP_NONE;
    (void)eos_error_trace_clear(&trace);
    session_t session = {0};
    eos_status_t st = session_start(&session, &trace, 1000u);
    printf("    session_start -> %s\n", eos_status_name(st));
    print_trace(&trace);
    if (anything_leaked() || (st != EOS_ERR_RANGE)) {
        exit_code = 1;
    }
    return exit_code;
}
