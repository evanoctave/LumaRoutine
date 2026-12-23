/*
 * Unit tests for eos_error.
 *
 * Built three times (see CMakeLists.txt): with the default options, with
 * EOS_ERROR_ASSERT_ENABLE=0 and with EOS_ERROR_ASSERT_TEXT=0. Only the assertion tests depend on
 * the configuration.
 *
 * This file defines its own eos_error_assert_failed(). That is the documented way to replace the
 * handler: the strong definition here wins over the library's weak default at link time. The
 * replacement records its arguments and longjmps back into the test, which lets a test observe
 * a failed assertion without the process dying. (The default handler is tested separately in
 * test_error_default_handler.c.)
 */
#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/error.h"
#include "utest.h"

/* ---- replacement assertion handler ------------------------------------------------------ */

static jmp_buf g_assert_jump;
static struct {
    unsigned calls;
    const char *file;
    uint32_t line;
    const char *expr;
} g_assert;

EOS_ERROR_NORETURN void eos_error_assert_failed(const char *file, uint32_t line, const char *expr)
{
    g_assert.calls++;
    g_assert.file = file;
    g_assert.line = line;
    g_assert.expr = expr;
    longjmp(g_assert_jump, 1);
}

/* Run fn(); report whether it ended in the assertion handler. Only globals change between
 * setjmp and longjmp, so no local needs to be volatile. */
static bool ends_in_assertion(void (*fn)(void))
{
    memset(&g_assert, 0, sizeof g_assert);
    if (setjmp(g_assert_jump) == 0) {
        fn();
        return false;
    }
    return true;
}

/* ---- helpers ---------------------------------------------------------------------------- */

static unsigned g_calls; /* how often step() / counted() ran */

static eos_status_t step(eos_status_t result)
{
    g_calls++;
    return result;
}

static int counted(int value)
{
    g_calls++;
    return value;
}

static uint32_t g_rng_state;

static uint32_t rng_next(void) /* xorshift32: identical sequence on every host */
{
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

static bool records_equal(const eos_error_record_t *a, const eos_error_record_t *b)
{
    return (a->file == b->file) && (a->status == b->status) && (a->line == b->line) &&
           (a->context == b->context);
}

/* ======================================================================================== */
/* EOS_TRY / EOS_CHECK                                                                       */
/* ======================================================================================== */

static eos_status_t two_steps(eos_status_t first, eos_status_t second)
{
    EOS_TRY(step(first));
    EOS_TRY(step(second));
    return EOS_OK;
}

TEST(try_propagates_the_first_failure_and_stops)
{
    g_calls = 0u;
    EXPECT_EQ_INT(EOS_OK, two_steps(EOS_OK, EOS_OK));
    EXPECT_EQ_UINT(2u, g_calls);

    g_calls = 0u;
    EXPECT_EQ_INT(EOS_ERR_IO, two_steps(EOS_ERR_IO, EOS_ERR_TIMEOUT));
    EXPECT_EQ_UINT(1u, g_calls); /* evaluated once, and the second step never ran */

    g_calls = 0u;
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, two_steps(EOS_OK, EOS_ERR_TIMEOUT));
    EXPECT_EQ_UINT(2u, g_calls);
}

static eos_status_t checked_length(size_t len)
{
    EOS_CHECK(len <= 8u, step(EOS_ERR_OVERFLOW));
    return EOS_OK;
}

TEST(check_returns_the_status_only_when_the_condition_fails)
{
    g_calls = 0u;
    EXPECT_EQ_INT(EOS_OK, checked_length(0u));
    EXPECT_EQ_INT(EOS_OK, checked_length(8u));
    EXPECT_EQ_UINT(0u, g_calls); /* the status expression is not evaluated on success */
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, checked_length(9u));
    EXPECT_EQ_UINT(1u, g_calls);
}

/* The macros must behave as single statements: this only compiles and works if they do. */
static eos_status_t unbraced_if_else(bool first_branch, eos_status_t a, eos_status_t b)
{
    if (first_branch)
        EOS_TRY(a);
    else
        EOS_CHECK(b == EOS_OK, b);
    return EOS_OK;
}

TEST(macros_are_single_statements)
{
    EXPECT_EQ_INT(EOS_ERR_BUSY, unbraced_if_else(true, EOS_ERR_BUSY, EOS_ERR_CRC));
    EXPECT_EQ_INT(EOS_ERR_CRC, unbraced_if_else(false, EOS_ERR_BUSY, EOS_ERR_CRC));
    EXPECT_EQ_INT(EOS_OK, unbraced_if_else(true, EOS_OK, EOS_ERR_CRC));
    EXPECT_EQ_INT(EOS_OK, unbraced_if_else(false, EOS_ERR_BUSY, EOS_OK));
}

/* ======================================================================================== */
/* goto-cleanup forms                                                                        */
/* ======================================================================================== */

/*
 * Three resources acquired in order A, B, C and released in reverse. `g_log` records what
 * happened; `fail_at` selects which step fails (0 = none, 4 = the work after all three).
 */
static char g_log[32];

static void log_event(char c)
{
    size_t n = strlen(g_log);
    if ((n + 1u) < sizeof g_log) {
        g_log[n] = c;
        g_log[n + 1u] = '\0';
    }
}

static eos_status_t acquire(char name, bool fail)
{
    if (fail) {
        return EOS_ERR_NOMEM;
    }
    log_event(name);
    return EOS_OK;
}

static eos_status_t three_resources(int fail_at, size_t work_len)
{
    eos_status_t st;

    EOS_TRY_GOTO(st, acquire('A', fail_at == 1), out);
    EOS_TRY_GOTO(st, acquire('B', fail_at == 2), release_a);
    EOS_TRY_GOTO(st, acquire('C', fail_at == 3), release_b);
    EOS_CHECK_GOTO(st, work_len <= 16u, EOS_ERR_RANGE, release_c);
    log_event('w');
    st = EOS_OK;

release_c:
    log_event('c');
release_b:
    log_event('b');
release_a:
    log_event('a');
out:
    return st;
}

TEST(goto_forms_release_exactly_what_was_acquired_in_reverse_order)
{
    static const struct {
        int fail_at;
        size_t work_len;
        eos_status_t expected;
        const char *log;
    } cases[] = {
        {0, 4u, EOS_OK, "ABCwcba"},        /* success: work done, everything released */
        {1, 4u, EOS_ERR_NOMEM, ""},        /* nothing acquired, nothing released */
        {2, 4u, EOS_ERR_NOMEM, "Aa"},
        {3, 4u, EOS_ERR_NOMEM, "ABba"},
        {0, 17u, EOS_ERR_RANGE, "ABCcba"}, /* check failed after all three: no work, full release */
    };

    for (size_t i = 0u; i < EOS_ARRAY_LEN(cases); i++) {
        g_log[0] = '\0';
        EXPECT_EQ_INT(cases[i].expected, three_resources(cases[i].fail_at, cases[i].work_len));
        EXPECT_EQ_STR(cases[i].log, g_log);
    }
}

/* ======================================================================================== */
/* EOS_REQUIRE                                                                               */
/* ======================================================================================== */

static eos_status_t needs_buffer(const uint8_t *data, size_t len)
{
    EOS_REQUIRE((data != NULL) || (len == 0u));
    EOS_REQUIRE(len <= 4u);
    return EOS_OK;
}

static eos_status_t needs_pointer(const int *p)
{
    EOS_REQUIRE_NOT_NULL(p);
    return (*p > 0) ? EOS_OK : EOS_ERR_RANGE;
}

static size_t length_or_zero(const char *s)
{
    EOS_REQUIRE_OR_RETURN(s != NULL, 0u);
    return strlen(s);
}

TEST(require_macros_return_err_arg_for_bad_arguments)
{
    uint8_t data[4] = {0};
    int positive = 5;
    int negative = -5;

    EXPECT_EQ_INT(EOS_OK, needs_buffer(data, 4u));
    EXPECT_EQ_INT(EOS_OK, needs_buffer(NULL, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, needs_buffer(NULL, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, needs_buffer(data, 5u));

    EXPECT_EQ_INT(EOS_ERR_ARG, needs_pointer(NULL));
    EXPECT_EQ_INT(EOS_OK, needs_pointer(&positive));
    EXPECT_EQ_INT(EOS_ERR_RANGE, needs_pointer(&negative));

    EXPECT_EQ_UINT(0u, length_or_zero(NULL));
    EXPECT_EQ_UINT(3u, length_or_zero("abc"));
}

/* ======================================================================================== */
/* Trace                                                                                     */
/* ======================================================================================== */

TEST(trace_init_validates_arguments)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[2];

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_init(NULL, storage, 2u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_init(&trace, NULL, 2u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_init(&trace, storage, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 2u));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(&trace));
    EXPECT_EQ_UINT(0u, eos_error_trace_total(&trace));
}

TEST(empty_trace_has_no_records)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[3];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 3u));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_error_trace_latest(&trace, &rec));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_error_trace_get(&trace, 0u, &rec));
}

TEST(trace_functions_reject_null)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[1];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_push(NULL, EOS_ERR_IO, "f.c", 1u, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_get(NULL, 0u, &rec));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_get(&trace, 0u, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_latest(NULL, &rec));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_latest(&trace, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_clear(NULL));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(NULL));
    EXPECT_EQ_UINT(0u, eos_error_trace_total(NULL));
}

TEST(zero_initialized_trace_is_rejected_not_dereferenced)
{
    static eos_error_trace_t trace; /* static storage: zeroed, never initialized */
    eos_error_record_t rec;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_trace_push(&trace, EOS_ERR_IO, "f.c", 1u, 0u));
    EXPECT_EQ_INT(EOS_ERR_IO, eos_error_note(&trace, EOS_ERR_IO, "f.c", 1u, 0u));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_error_trace_latest(&trace, &rec));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(&trace));
}

TEST(records_come_back_oldest_first_with_all_fields)
{
    static const char file_a[] = "a.c";
    static const char file_b[] = "b.c";
    eos_error_trace_t trace;
    eos_error_record_t storage[4];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 4u));
    EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_IO, file_a, 10u, 0x11u));
    EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_CRC, file_b, 20u, 0xFFFFFFFFu));
    EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_OK, NULL, 0u, 0u)); /* stored as given */

    EXPECT_EQ_UINT(3u, eos_error_trace_count(&trace));
    EXPECT_EQ_UINT(3u, eos_error_trace_total(&trace));

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 0u, &rec));
    EXPECT_EQ_INT(EOS_ERR_IO, rec.status);
    EXPECT_EQ_PTR(file_a, rec.file); /* the pointer is stored, the string is not copied */
    EXPECT_EQ_UINT(10u, rec.line);
    EXPECT_EQ_UINT(0x11u, rec.context);

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 1u, &rec));
    EXPECT_EQ_INT(EOS_ERR_CRC, rec.status);
    EXPECT_EQ_PTR(file_b, rec.file);
    EXPECT_EQ_UINT(20u, rec.line);
    EXPECT_EQ_UINT(0xFFFFFFFFu, rec.context);

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_latest(&trace, &rec));
    EXPECT_EQ_INT(EOS_OK, rec.status);
    EXPECT_NULL(rec.file);

    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_error_trace_get(&trace, 3u, &rec));
}

TEST(full_trace_overwrites_the_oldest_and_keeps_counting)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[3];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 3u));
    for (uint32_t i = 1u; i <= 10u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_IO, "f.c", i, i * 100u));
        EXPECT_EQ_UINT((i < 3u) ? i : 3u, eos_error_trace_count(&trace));
        EXPECT_EQ_UINT(i, eos_error_trace_total(&trace));
    }
    /* Pushed lines 1..10 into 3 slots: 8, 9, 10 remain, oldest first; 7 were lost. */
    for (size_t i = 0u; i < 3u; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, i, &rec));
        EXPECT_EQ_UINT(8u + i, rec.line);
        EXPECT_EQ_UINT((8u + i) * 100u, rec.context);
    }
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_error_trace_get(&trace, 3u, &rec));
    EXPECT_EQ_UINT(7u, eos_error_trace_total(&trace) - eos_error_trace_count(&trace));
}

TEST(trace_with_one_slot_keeps_only_the_latest)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[1];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 1u));
    for (uint32_t i = 1u; i <= 5u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_BUSY, "f.c", i, 0u));
        ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 0u, &rec));
        EXPECT_EQ_UINT(i, rec.line);
        ASSERT_EQ_INT(EOS_OK, eos_error_trace_latest(&trace, &rec));
        EXPECT_EQ_UINT(i, rec.line);
        EXPECT_EQ_UINT(1u, eos_error_trace_count(&trace));
    }
    EXPECT_EQ_UINT(5u, eos_error_trace_total(&trace));
}

TEST(clear_empties_the_trace_and_it_can_be_reused)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[2];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 2u));
    for (uint32_t i = 1u; i <= 3u; i++) {
        (void)eos_error_trace_push(&trace, EOS_ERR_IO, "f.c", i, 0u);
    }
    EXPECT_EQ_INT(EOS_OK, eos_error_trace_clear(&trace));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(&trace));
    EXPECT_EQ_UINT(0u, eos_error_trace_total(&trace));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_error_trace_latest(&trace, &rec));

    EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_CRC, "g.c", 77u, 0u));
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 0u, &rec));
    EXPECT_EQ_UINT(77u, rec.line);
    EXPECT_EQ_UINT(1u, eos_error_trace_total(&trace));
}

TEST(total_saturates_and_the_ring_keeps_working)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[2];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 2u));
    (void)eos_error_trace_push(&trace, EOS_ERR_IO, "f.c", 1u, 0u);
    /* 2^32 pushes would take too long: preset the private counter just below its limit. */
    trace.total = UINT32_MAX - 1u;
    for (uint32_t i = 2u; i <= 5u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, EOS_ERR_IO, "f.c", i, 0u));
    }
    EXPECT_EQ_UINT(UINT32_MAX, eos_error_trace_total(&trace));
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 0u, &rec));
    EXPECT_EQ_UINT(4u, rec.line);
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 1u, &rec));
    EXPECT_EQ_UINT(5u, rec.line);
}

/*
 * Model: every record pushed since the last clear, in a plain array. The trace must always show
 * the last min(pushed, capacity) of them, oldest first.
 */
TEST(randomized_trace_matches_a_simple_model)
{
    enum { MAX_CAPACITY = 9, STEPS = 6000, MODEL_SIZE = STEPS };
    static eos_error_record_t model[MODEL_SIZE];
    static const char *const files[] = {"a.c", "b.c", NULL};
    eos_error_trace_t trace;
    eos_error_record_t storage[MAX_CAPACITY];
    size_t capacity = 4u;
    size_t pushed = 0u;
    bool wrapped = false;

    g_rng_state = 0x0BADF00Du; /* fixed seed */
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, capacity));

    for (int i = 0; i < STEPS; i++) {
        uint32_t r = rng_next();
        uint32_t choice = r % 100u;

        if (choice < 2u) { /* clear */
            ASSERT_EQ_INT(EOS_OK, eos_error_trace_clear(&trace));
            pushed = 0u;
        } else if (choice < 4u) { /* start over with another capacity (1..MAX) */
            capacity = 1u + ((size_t)(r >> 8) % (size_t)MAX_CAPACITY);
            ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, capacity));
            pushed = 0u;
        } else { /* push */
            eos_error_record_t rec = {
                .file = files[(r >> 8) % EOS_ARRAY_LEN(files)],
                .status = (eos_status_t)(-(int)((r >> 12) % 19u)),
                .line = r >> 16,
                .context = rng_next(),
            };
            model[pushed++] = rec;
            ASSERT_EQ_INT(EOS_OK, eos_error_trace_push(&trace, rec.status, rec.file, rec.line, rec.context));
        }

        size_t expected_count = (pushed < capacity) ? pushed : capacity;
        ASSERT_EQ_UINT(expected_count, eos_error_trace_count(&trace));
        ASSERT_EQ_UINT(pushed, eos_error_trace_total(&trace));
        for (size_t k = 0u; k < expected_count; k++) {
            eos_error_record_t got;
            ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, k, &got));
            ASSERT_TRUE(records_equal(&model[pushed - expected_count + k], &got));
        }
        eos_error_record_t latest;
        if (expected_count == 0u) {
            ASSERT_EQ_INT(EOS_ERR_EMPTY, eos_error_trace_latest(&trace, &latest));
        } else {
            ASSERT_EQ_INT(EOS_OK, eos_error_trace_latest(&trace, &latest));
            ASSERT_TRUE(records_equal(&model[pushed - 1u], &latest));
        }
        ASSERT_EQ_INT(EOS_ERR_RANGE, eos_error_trace_get(&trace, expected_count, &latest));
        if (pushed > (2u * capacity)) {
            wrapped = true;
        }
    }
    EXPECT_TRUE(wrapped); /* the run really exercised wraparound */
}

/* ======================================================================================== */
/* EOS_ERROR_NOTE and the _CTX macros                                                        */
/* ======================================================================================== */

TEST(note_records_errors_only_and_always_returns_the_status)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[4];
    eos_error_record_t rec;
    uint32_t line;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 4u));

    EXPECT_EQ_INT(EOS_OK, EOS_ERROR_NOTE(&trace, EOS_OK, 1u));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(&trace)); /* success is not an event */

    line = (uint32_t)__LINE__ + 1u;
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, EOS_ERROR_NOTE(&trace, EOS_ERR_TIMEOUT, 250u));
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_latest(&trace, &rec));
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, rec.status);
    EXPECT_EQ_UINT(line, rec.line);
    EXPECT_EQ_UINT(250u, rec.context);
    EXPECT_EQ_STR("test_error.c", eos_error_basename(rec.file));

    /* No trace: the status still passes through, nothing crashes. */
    EXPECT_EQ_INT(EOS_ERR_CRC, EOS_ERROR_NOTE(NULL, EOS_ERR_CRC, 0u));

    /* The status expression is evaluated exactly once. */
    g_calls = 0u;
    EXPECT_EQ_INT(EOS_ERR_IO, EOS_ERROR_NOTE(&trace, step(EOS_ERR_IO), 0u));
    EXPECT_EQ_UINT(1u, g_calls);

    /* A context wider than 32 bits keeps its low 32 bits. */
    EXPECT_EQ_INT(EOS_ERR_RANGE, EOS_ERROR_NOTE(&trace, EOS_ERR_RANGE, 0x1122334455667788ull));
    ASSERT_EQ_INT(EOS_OK, eos_error_trace_latest(&trace, &rec));
    EXPECT_EQ_UINT(0x55667788u, rec.context);
}

static uint32_t g_low_line;
static uint32_t g_mid_line;

static eos_status_t low_level(eos_error_trace_t *trace, uint32_t address, bool fail)
{
    g_low_line = (uint32_t)__LINE__ + 1u;
    EOS_CHECK_CTX(trace, !fail, EOS_ERR_IO, address);
    return EOS_OK;
}

static eos_status_t mid_level(eos_error_trace_t *trace, bool fail)
{
    g_mid_line = (uint32_t)__LINE__ + 1u;
    EOS_TRY_CTX(trace, low_level(trace, 0x48u, fail), 7u);
    return EOS_OK;
}

TEST(ctx_macros_leave_one_record_per_layer_origin_first)
{
    eos_error_trace_t trace;
    eos_error_record_t storage[4];
    eos_error_record_t rec;

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_init(&trace, storage, 4u));
    EXPECT_EQ_INT(EOS_OK, mid_level(&trace, false));
    EXPECT_EQ_UINT(0u, eos_error_trace_count(&trace));

    EXPECT_EQ_INT(EOS_ERR_IO, mid_level(&trace, true));
    ASSERT_EQ_UINT(2u, eos_error_trace_count(&trace));

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 0u, &rec)); /* where it started */
    EXPECT_EQ_INT(EOS_ERR_IO, rec.status);
    EXPECT_EQ_UINT(g_low_line, rec.line);
    EXPECT_EQ_UINT(0x48u, rec.context);

    ASSERT_EQ_INT(EOS_OK, eos_error_trace_get(&trace, 1u, &rec)); /* who passed it on */
    EXPECT_EQ_INT(EOS_ERR_IO, rec.status);
    EXPECT_EQ_UINT(g_mid_line, rec.line);
    EXPECT_EQ_UINT(7u, rec.context);

    /* The same code works without a trace. */
    EXPECT_EQ_INT(EOS_ERR_IO, mid_level(NULL, true));
    EXPECT_EQ_INT(EOS_OK, mid_level(NULL, false));
}

/* ======================================================================================== */
/* Formatting                                                                                */
/* ======================================================================================== */

TEST(basename_returns_the_last_path_component)
{
    EXPECT_EQ_STR("c.c", eos_error_basename("/a/b/c.c"));
    EXPECT_EQ_STR("c.c", eos_error_basename("c.c"));
    EXPECT_EQ_STR("c.c", eos_error_basename("a\\b\\c.c"));
    EXPECT_EQ_STR("c.c", eos_error_basename("a/b\\c.c"));
    EXPECT_EQ_STR("", eos_error_basename("dir/"));
    EXPECT_EQ_STR("", eos_error_basename(""));
    EXPECT_EQ_STR("?", eos_error_basename(NULL));
}

TEST(format_renders_every_field)
{
    char buf[EOS_ERROR_FORMAT_SIZE];
    eos_error_record_t rec = {.file = "src/drivers/sensor.c", .status = EOS_ERR_TIMEOUT, .line = 57u, .context = 0x48u};

    EXPECT_EQ_INT(EOS_OK, eos_error_format(&rec, buf, sizeof buf));
    EXPECT_EQ_STR("EOS_ERR_TIMEOUT at sensor.c:57 ctx=0x00000048", buf);

    rec = (eos_error_record_t){.file = NULL, .status = EOS_OK, .line = 0u, .context = 0u};
    EXPECT_EQ_INT(EOS_OK, eos_error_format(&rec, buf, sizeof buf));
    EXPECT_EQ_STR("EOS_OK at ?:0 ctx=0x00000000", buf);

    rec = (eos_error_record_t){.file = "x.c", .status = (eos_status_t)1234, .line = UINT32_MAX, .context = 0xDEADBEEFu};
    EXPECT_EQ_INT(EOS_OK, eos_error_format(&rec, buf, sizeof buf));
    EXPECT_EQ_STR("EOS_? at x.c:4294967295 ctx=0xDEADBEEF", buf);

    rec.line = 1000000u; /* interior zeros must be printed */
    EXPECT_EQ_INT(EOS_OK, eos_error_format(&rec, buf, sizeof buf));
    EXPECT_EQ_STR("EOS_? at x.c:1000000 ctx=0xDEADBEEF", buf);
}

TEST(format_rejects_bad_arguments)
{
    char buf[8] = "canary";
    eos_error_record_t rec = {.file = "x.c", .status = EOS_ERR_IO, .line = 1u, .context = 0u};

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_format(NULL, buf, sizeof buf));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_format(&rec, NULL, sizeof buf));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_error_format(&rec, buf, 0u));
    EXPECT_EQ_STR("canary", buf);
}

TEST(format_truncates_safely_at_every_buffer_size)
{
    static const char full[] = "EOS_ERR_CRC at frame.c:321 ctx=0x0000ABCD";
    eos_error_record_t rec = {.file = "proto/frame.c", .status = EOS_ERR_CRC, .line = 321u, .context = 0xABCDu};
    size_t full_len = sizeof full - 1u;

    for (size_t size = 1u; size <= (full_len + 3u); size++) {
        char buf[64];
        memset(buf, '#', sizeof buf);

        eos_status_t st = eos_error_format(&rec, buf, size);
        size_t expected_len = (size > full_len) ? full_len : (size - 1u);

        EXPECT_EQ_INT((size > full_len) ? EOS_OK : EOS_ERR_OVERFLOW, st);
        EXPECT_EQ_UINT(0u, (unsigned char)buf[expected_len]);       /* always terminated */
        EXPECT_EQ_MEM(full, buf, expected_len);                     /* a prefix of the full text */
        for (size_t k = expected_len + 1u; k < sizeof buf; k++) {   /* nothing written past it */
            ASSERT_EQ_UINT((unsigned char)'#', (unsigned char)buf[k]);
        }
    }
}

/* Guards the promise made for EOS_ERROR_FORMAT_SIZE against future additions to the status table. */
TEST(format_size_macro_fits_every_status_with_a_30_character_file_name)
{
    static const char file30[] = "some/dir/abcdefghijklmnopqrstuvwxyz.c.h"; /* basename: 30 chars */
    char buf[EOS_ERROR_FORMAT_SIZE];

    ASSERT_EQ_UINT(30u, strlen(eos_error_basename(file30)));
#define FORMAT_ONE(name, value, text)                                                         \
    {                                                                                         \
        eos_error_record_t rec = {.file = file30, .status = name, .line = UINT32_MAX, .context = UINT32_MAX}; \
        EXPECT_EQ_INT(EOS_OK, eos_error_format(&rec, buf, sizeof buf));                       \
        EXPECT_TRUE(strncmp(buf, #name " at ", strlen(#name " at ")) == 0);                   \
    }
    EOS_STATUS_TABLE(FORMAT_ONE)
#undef FORMAT_ONE
}

/* ======================================================================================== */
/* Assertions (through the replacement handler at the top of this file)                      */
/* ======================================================================================== */

static uint32_t g_expected_line;

static void assert_that_holds(void)
{
    EOS_ASSERT(counted(1) == 1);
    EOS_PRECONDITION(counted(2) == 2);
}

static void assert_that_fails(void)
{
    g_expected_line = (uint32_t)__LINE__ + 1u;
    EOS_ASSERT(counted(1) == 2);
}

static void precondition_that_fails(void)
{
    const int *p = NULL;
    g_expected_line = (uint32_t)__LINE__ + 1u;
    EOS_PRECONDITION(p != NULL);
}

static void panic(void)
{
    g_expected_line = (uint32_t)__LINE__ + 1u;
    EOS_PANIC("state machine in impossible state");
}

/* EOS_ASSERT is an expression of type void, like the standard assert: usable with the comma
 * operator and in an unbraced if. */
static int assert_in_expression(int v)
{
    if (v > 0)
        EOS_ASSERT(v < 100);
    return (EOS_ASSERT(v != 13), v + 1);
}

TEST(panic_always_calls_the_handler)
{
    ASSERT_TRUE(ends_in_assertion(panic));
    EXPECT_EQ_UINT(1u, g_assert.calls);
    EXPECT_EQ_UINT(g_expected_line, g_assert.line);
    EXPECT_EQ_STR("test_error.c", eos_error_basename(g_assert.file));
#if EOS_ERROR_ASSERT_TEXT
    EXPECT_EQ_STR("state machine in impossible state", g_assert.expr);
#else
    EXPECT_EQ_STR("", g_assert.expr);
#endif
}

#if EOS_ERROR_ASSERT_ENABLE

TEST(assertions_that_hold_do_nothing_and_evaluate_once)
{
    g_calls = 0u;
    EXPECT_FALSE(ends_in_assertion(assert_that_holds));
    EXPECT_EQ_UINT(0u, g_assert.calls);
    EXPECT_EQ_UINT(2u, g_calls);
    EXPECT_EQ_INT(6, assert_in_expression(5));
}

TEST(failed_assert_reports_file_line_and_expression)
{
    g_calls = 0u;
    ASSERT_TRUE(ends_in_assertion(assert_that_fails));
    EXPECT_EQ_UINT(1u, g_assert.calls);
    EXPECT_EQ_UINT(1u, g_calls); /* condition evaluated exactly once */
    EXPECT_EQ_UINT(g_expected_line, g_assert.line);
    EXPECT_EQ_STR("test_error.c", eos_error_basename(g_assert.file));
#if EOS_ERROR_ASSERT_TEXT
    EXPECT_EQ_STR("counted(1) == 2", g_assert.expr);
#else
    EXPECT_EQ_STR("", g_assert.expr);
#endif
}

TEST(failed_precondition_is_labelled_as_such)
{
    ASSERT_TRUE(ends_in_assertion(precondition_that_fails));
    EXPECT_EQ_UINT(g_expected_line, g_assert.line);
#if EOS_ERROR_ASSERT_TEXT
    EXPECT_EQ_STR("precondition: p != NULL", g_assert.expr);
#else
    EXPECT_EQ_STR("", g_assert.expr);
#endif
}

#else /* assertions compiled out */

TEST(disabled_assertions_evaluate_nothing_and_never_fire)
{
    g_calls = 0u;
    EXPECT_FALSE(ends_in_assertion(assert_that_holds));
    EXPECT_FALSE(ends_in_assertion(assert_that_fails));
    EXPECT_FALSE(ends_in_assertion(precondition_that_fails));
    EXPECT_EQ_UINT(0u, g_calls); /* counted() was never called */
    EXPECT_EQ_INT(14, assert_in_expression(13));
    EXPECT_EQ_INT(4, counted(4)); /* keeps counted() referenced in this configuration */
}

#endif /* EOS_ERROR_ASSERT_ENABLE */

int main(void)
{
    RUN_TEST(try_propagates_the_first_failure_and_stops);
    RUN_TEST(check_returns_the_status_only_when_the_condition_fails);
    RUN_TEST(macros_are_single_statements);
    RUN_TEST(goto_forms_release_exactly_what_was_acquired_in_reverse_order);
    RUN_TEST(require_macros_return_err_arg_for_bad_arguments);
    RUN_TEST(trace_init_validates_arguments);
    RUN_TEST(empty_trace_has_no_records);
    RUN_TEST(trace_functions_reject_null);
    RUN_TEST(zero_initialized_trace_is_rejected_not_dereferenced);
    RUN_TEST(records_come_back_oldest_first_with_all_fields);
    RUN_TEST(full_trace_overwrites_the_oldest_and_keeps_counting);
    RUN_TEST(trace_with_one_slot_keeps_only_the_latest);
    RUN_TEST(clear_empties_the_trace_and_it_can_be_reused);
    RUN_TEST(total_saturates_and_the_ring_keeps_working);
    RUN_TEST(randomized_trace_matches_a_simple_model);
    RUN_TEST(note_records_errors_only_and_always_returns_the_status);
    RUN_TEST(ctx_macros_leave_one_record_per_layer_origin_first);
    RUN_TEST(basename_returns_the_last_path_component);
    RUN_TEST(format_renders_every_field);
    RUN_TEST(format_rejects_bad_arguments);
    RUN_TEST(format_truncates_safely_at_every_buffer_size);
    RUN_TEST(format_size_macro_fits_every_status_with_a_30_character_file_name);
    RUN_TEST(panic_always_calls_the_handler);
#if EOS_ERROR_ASSERT_ENABLE
    RUN_TEST(assertions_that_hold_do_nothing_and_evaluate_once);
    RUN_TEST(failed_assert_reports_file_line_and_expression);
    RUN_TEST(failed_precondition_is_labelled_as_such);
#else
    RUN_TEST(disabled_assertions_evaluate_nothing_and_never_fire);
#endif
    return UTEST_REPORT();
}
