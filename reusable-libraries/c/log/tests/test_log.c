/**
 * @file test_log.c
 * @brief Single-threaded tests of eos_log. Interrupts are simulated by logging from inside the
 *        clock callback, which runs after a record slot is reserved and before it is committed.
 */
#include <stdio.h>
#include <string.h>

#include "eos/log.h"
#include "utest.h"

int compiled_out_run(eos_log_t *log); /* test_log_compiled_out.c */

/* ---- capture sink -------------------------------------------------------------------------- */

#define CAPTURE_MAX 64

struct capture {
    eos_log_record_t rec[CAPTURE_MAX];
    size_t count; /* records received, may exceed CAPTURE_MAX */
};

static void capture_sink(const eos_log_record_t *rec, void *ctx)
{
    struct capture *c = ctx;
    if (c->count < CAPTURE_MAX) {
        c->rec[c->count] = *rec;
    }
    c->count++;
}

/* A fresh logger with one capture sink that accepts everything. */
static void setup(eos_log_t *log, struct capture *c)
{
    memset(c, 0, sizeof *c);
    (void)eos_log_init(log);
    (void)eos_log_add_sink(log, capture_sink, c, EOS_LOG_LEVEL_TRACE);
}

/* ---- setup and arguments ------------------------------------------------------------------- */

static void dummy_lock(void *ctx)
{
    (void)ctx;
}

TEST(argument_errors)
{
    eos_log_t log;
    eos_log_record_t ring[1];
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_init(NULL));
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_clock(NULL, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_lock(NULL, NULL, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_lock(&log, dummy_lock, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_lock(&log, NULL, dummy_lock, NULL));
    EXPECT_EQ_INT(EOS_OK, eos_log_set_lock(&log, NULL, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_level(NULL, EOS_LOG_LEVEL_INFO));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_level(&log, EOS_LOG_LEVEL_OFF + 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_module_level(NULL, "a", 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_module_level(&log, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_module_level(&log, "a", EOS_LOG_LEVEL_OFF + 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_clear_module_level(NULL, "a"));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_clear_module_level(&log, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_add_sink(NULL, capture_sink, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_add_sink(&log, NULL, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_add_sink(&log, capture_sink, NULL, EOS_LOG_LEVEL_OFF + 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_remove_sink(NULL, capture_sink, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_remove_sink(&log, NULL, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_sink_level(NULL, capture_sink, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_sink_level(&log, NULL, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG,
                  eos_log_set_sink_level(&log, capture_sink, NULL, EOS_LOG_LEVEL_OFF + 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_deferred(NULL, ring, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_deferred(&log, ring, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_log_set_deferred(&log, NULL, 1));

    EXPECT_EQ_INT(EOS_LOG_LEVEL_OFF, eos_log_get_level(NULL));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_OFF, eos_log_module_level(NULL, "a"));
    EXPECT_FALSE(eos_log_enabled(NULL, EOS_LOG_LEVEL_FATAL, "a"));
    EXPECT_EQ_UINT(0, eos_log_flush(NULL, EOS_LOG_FLUSH_ALL));
    EXPECT_EQ_UINT(0, eos_log_pending(NULL));
    EXPECT_EQ_UINT(0, eos_log_dropped(NULL));
}

TEST(null_and_out_of_range_logging_calls_do_nothing)
{
    eos_log_t log;
    struct capture c;
    /* Called through a pointer: the compiler's format check would reject a NULL format. */
    void (*unchecked_write)(eos_log_t *, eos_log_level_t, const char *, const char *, int,
                            const char *, ...) = eos_log_write;
    setup(&log, &c);
    eos_log_write(NULL, EOS_LOG_LEVEL_INFO, "a", NULL, 0, "x");
    unchecked_write(&log, EOS_LOG_LEVEL_INFO, "a", NULL, 0, NULL);
    eos_log_write(&log, EOS_LOG_LEVEL_OFF, "a", NULL, 0, "x");
    eos_log_puts(NULL, EOS_LOG_LEVEL_INFO, "a", NULL, 0, "x");
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "a", NULL, 0, NULL);
    eos_log_puts(&log, EOS_LOG_LEVEL_OFF, "a", NULL, 0, "x");
    eos_log_hexdump(NULL, EOS_LOG_LEVEL_INFO, "a", "x", 1);
    eos_log_hexdump(&log, EOS_LOG_LEVEL_INFO, "a", NULL, 1);
    eos_log_hexdump(&log, EOS_LOG_LEVEL_INFO, "a", "x", 0);
    eos_log_hexdump(&log, EOS_LOG_LEVEL_OFF, "a", "x", 1);
    EXPECT_EQ_UINT(0, c.count);
}

static uint32_t fixed_clock(void *ctx)
{
    return *(const uint32_t *)ctx;
}

TEST(record_carries_all_fields)
{
    eos_log_t log;
    struct capture c;
    uint32_t now = UINT32_MAX;
    setup(&log, &c);
    ASSERT_EQ_INT(EOS_OK, eos_log_set_clock(&log, fixed_clock, &now));
    const int line = __LINE__ + 1;
    EOS_LOG_WARN_TO(&log, "net", "retry %u of %u", 2u, 3u);
    ASSERT_EQ_UINT(1, c.count);
    EXPECT_EQ_UINT(UINT32_MAX, c.rec[0].timestamp);
    EXPECT_EQ_STR("net", c.rec[0].tag);
    EXPECT_EQ_STR(__FILE__, c.rec[0].file);
    EXPECT_EQ_INT(line, c.rec[0].line);
    EXPECT_EQ_INT(EOS_LOG_LEVEL_WARN, c.rec[0].level);
    EXPECT_EQ_INT(0, c.rec[0].flags);
    EXPECT_EQ_STR("retry 2 of 3", c.rec[0].msg);
    EXPECT_EQ_UINT(strlen(c.rec[0].msg), c.rec[0].len);

    ASSERT_EQ_INT(EOS_OK, eos_log_set_clock(&log, NULL, NULL));
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, NULL, NULL, 99, "no tag");
    EXPECT_EQ_UINT(0, c.rec[1].timestamp);
    EXPECT_EQ_STR("", c.rec[1].tag);
    EXPECT_NULL(c.rec[1].file);
    EXPECT_EQ_UINT(0, c.rec[1].line);
}

TEST(truncation_boundaries)
{
    eos_log_t log;
    struct capture c;
    char text[2 * EOS_LOG_MSG_MAX];
    setup(&log, &c);
    memset(text, 'x', sizeof text);

    /* Both producers: longest message that fits, one byte too long, far too long, empty. */
    const size_t lengths[] = {EOS_LOG_MSG_MAX - 1, EOS_LOG_MSG_MAX, sizeof text - 1, 0};
    for (size_t i = 0; i < 4; i++) {
        c.count = 0;
        text[lengths[i]] = '\0';
        eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "t", NULL, 0, text);
        eos_log_write(&log, EOS_LOG_LEVEL_INFO, "t", NULL, 0, "%s", text);
        text[lengths[i]] = 'x';
        ASSERT_EQ_UINT(2, c.count);
        const bool cut = lengths[i] >= EOS_LOG_MSG_MAX;
        for (size_t r = 0; r < 2; r++) {
            EXPECT_EQ_UINT(cut ? EOS_LOG_MSG_MAX - 1 : lengths[i], c.rec[r].len);
            EXPECT_EQ_UINT(c.rec[r].len, strlen(c.rec[r].msg));
            EXPECT_EQ_INT(cut ? EOS_LOG_FLAG_TRUNCATED : 0, c.rec[r].flags);
            if (cut) {
                EXPECT_EQ_STR("x...", &c.rec[r].msg[c.rec[r].len - 4]);
            }
        }
    }
}

/* ---- filtering ------------------------------------------------------------------------------ */

TEST(global_and_module_thresholds)
{
    eos_log_t log;
    struct capture c;
    setup(&log, &c);
    EXPECT_EQ_INT(EOS_LOG_LEVEL_TRACE, eos_log_get_level(&log));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_level(&log, EOS_LOG_LEVEL_WARN));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, "chatty", EOS_LOG_LEVEL_DEBUG));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, "quiet", EOS_LOG_LEVEL_OFF));

    char tag[] = "chatty"; /* a different pointer: tags are compared as strings */
    EOS_LOG_DEBUG_TO(&log, tag, "below global, allowed by override");
    EOS_LOG_TRACE_TO(&log, "chatty", "below override");
    EOS_LOG_FATAL_TO(&log, "quiet", "silenced");
    EOS_LOG_INFO_TO(&log, "other", "below global");
    EOS_LOG_WARN_TO(&log, "other", "at global");
    EXPECT_EQ_UINT(2, c.count);
    EXPECT_EQ_INT(EOS_LOG_LEVEL_DEBUG, eos_log_module_level(&log, "chatty"));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_WARN, eos_log_module_level(&log, "other"));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_WARN, eos_log_module_level(&log, NULL));
    EXPECT_TRUE(eos_log_enabled(&log, EOS_LOG_LEVEL_DEBUG, "chatty"));
    EXPECT_FALSE(eos_log_enabled(&log, EOS_LOG_LEVEL_DEBUG, NULL));
    EXPECT_FALSE(eos_log_enabled(&log, EOS_LOG_LEVEL_OFF, "chatty"));

    ASSERT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, "chatty", EOS_LOG_LEVEL_ERROR));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_ERROR, eos_log_module_level(&log, "chatty"));
    ASSERT_EQ_INT(EOS_OK, eos_log_clear_module_level(&log, "chatty"));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_WARN, eos_log_module_level(&log, "chatty"));
    EXPECT_EQ_INT(EOS_LOG_LEVEL_OFF, eos_log_module_level(&log, "quiet"));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_log_clear_module_level(&log, "chatty"));
}

TEST(module_table_full)
{
    static const char *const tags[] = {"m0", "m1", "m2", "m3", "m4", "m5", "m6", "m7",
                                       "m8", "m9", "m10", "m11", "m12", "m13", "m14", "m15"};
    eos_log_t log;
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    ASSERT_TRUE(EOS_LOG_MAX_MODULES < 16);
    for (size_t i = 0; i < EOS_LOG_MAX_MODULES; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, tags[i], EOS_LOG_LEVEL_ERROR));
    }
    EXPECT_EQ_INT(EOS_ERR_FULL,
                  eos_log_set_module_level(&log, tags[EOS_LOG_MAX_MODULES], 0));
    /* Changing an existing override still works on a full table. */
    EXPECT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, "m0", EOS_LOG_LEVEL_FATAL));
}

static char order[16];
static size_t order_len;

static void order_sink(const eos_log_record_t *rec, void *ctx)
{
    (void)rec;
    if (order_len < sizeof order - 1) {
        order[order_len++] = *(const char *)ctx;
    }
}

TEST(sink_registration_order_levels_and_limits)
{
    eos_log_t log;
    static char names[] = "abcdefghij";
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    ASSERT_TRUE(EOS_LOG_MAX_SINKS >= 3 && EOS_LOG_MAX_SINKS < 10);
    EXPECT_FALSE(eos_log_enabled(&log, EOS_LOG_LEVEL_FATAL, "x")); /* no sinks */
    for (size_t i = 0; i < EOS_LOG_MAX_SINKS; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(&log, order_sink, &names[i], EOS_LOG_LEVEL_INFO));
    }
    EXPECT_EQ_INT(EOS_ERR_EXISTS, eos_log_add_sink(&log, order_sink, &names[0], 0));
    EXPECT_EQ_INT(EOS_ERR_FULL,
                  eos_log_add_sink(&log, order_sink, &names[EOS_LOG_MAX_SINKS], 0));
    EXPECT_EQ_INT(EOS_OK, eos_log_remove_sink(&log, order_sink, &names[0]));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_log_remove_sink(&log, order_sink, &names[0]));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_log_set_sink_level(&log, order_sink, &names[0], 0));
    EXPECT_EQ_INT(EOS_OK,
                  eos_log_set_sink_level(&log, order_sink, &names[1], EOS_LOG_LEVEL_ERROR));

    order_len = 0;
    memset(order, 0, sizeof order);
    eos_log_puts(&log, EOS_LOG_LEVEL_DEBUG, "x", NULL, 0, "nobody");
    eos_log_puts(&log, EOS_LOG_LEVEL_WARN, "x", NULL, 0, "all but b");
    EXPECT_EQ_STR("cd", order);
    EXPECT_FALSE(eos_log_enabled(&log, EOS_LOG_LEVEL_DEBUG, "x"));
}

TEST(compile_time_level_removes_calls_and_location)
{
    eos_log_t log;
    struct capture c;
    setup(&log, &c);
    EXPECT_EQ_INT(1, compiled_out_run(&log)); /* only the WARN argument was evaluated */
    ASSERT_EQ_UINT(2, c.count);
    EXPECT_EQ_STR("w 1", c.rec[0].msg);
    EXPECT_NULL(c.rec[0].file);
    EXPECT_EQ_UINT(0, c.rec[0].line);
}

TEST(default_logger_is_silent_until_configured)
{
    struct capture c;
    memset(&c, 0, sizeof c);
    eos_log_t *def = eos_log_default();
    ASSERT_NOT_NULL(def);
    EXPECT_TRUE(def == eos_log_default());
    EXPECT_FALSE(eos_log_enabled(def, EOS_LOG_LEVEL_FATAL, "x"));
    EOS_LOG_ERROR("x", "goes nowhere");
    ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(def, capture_sink, &c, EOS_LOG_LEVEL_TRACE));
    EOS_LOG_TRACE("x", "%d", 0);
    EOS_LOG_DEBUG("x", "%d", 1);
    EOS_LOG_INFO("x", "%d", 2);
    EOS_LOG_WARN("x", "%d", 3);
    EOS_LOG_ERROR("x", "%d", 4);
    EOS_LOG_FATAL("x", "%d", 5);
    ASSERT_EQ_UINT(6, c.count);
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ_INT(i, c.rec[i].level);
        EXPECT_EQ_INT('0' + i, c.rec[i].msg[0]);
    }
    EXPECT_EQ_INT(EOS_OK, eos_log_init(def));
}

/* ---- locking -------------------------------------------------------------------------------- */

struct lock_probe {
    int depth;
    int locks;
    int bad;           /* nested lock or unbalanced unlock */
    int depth_in_sink; /* lock depth the sink last saw */
};

static void probe_lock(void *ctx)
{
    struct lock_probe *p = ctx;
    p->bad += (p->depth != 0);
    p->depth++;
    p->locks++;
}

static void probe_unlock(void *ctx)
{
    struct lock_probe *p = ctx;
    p->bad += (p->depth != 1);
    p->depth--;
}

static void probe_sink(const eos_log_record_t *rec, void *ctx)
{
    (void)rec;
    struct lock_probe *p = ctx;
    p->depth_in_sink = p->depth;
}

TEST(lock_is_balanced_never_nested_and_released_during_flush)
{
    eos_log_t log;
    struct lock_probe p = {0, 0, 0, -1};
    eos_log_record_t ring[2];
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_lock(&log, probe_lock, probe_unlock, &p));
    ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(&log, probe_sink, &p, EOS_LOG_LEVEL_INFO));

    p.locks = 0;
    eos_log_puts(&log, EOS_LOG_LEVEL_DEBUG, "x", NULL, 0, "filtered");
    EXPECT_EQ_INT(1, p.locks);
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "x", NULL, 0, "immediate");
    EXPECT_EQ_INT(1, p.depth_in_sink);

    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 2));
    p.depth_in_sink = -1;
    for (int i = 0; i < 3; i++) { /* the third is dropped */
        eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "x", NULL, 0, "queued");
    }
    EXPECT_EQ_INT(-1, p.depth_in_sink);
    EXPECT_EQ_UINT(2, eos_log_flush(&log, EOS_LOG_FLUSH_ALL));
    EXPECT_EQ_INT(0, p.depth_in_sink);
    (void)eos_log_get_level(&log);
    (void)eos_log_module_level(&log, "x");
    (void)eos_log_enabled(&log, 0, "x");
    (void)eos_log_dropped(&log);
    (void)eos_log_set_module_level(&log, "x", 0);
    (void)eos_log_clear_module_level(&log, "x");
    (void)eos_log_set_sink_level(&log, probe_sink, &p, 0);
    (void)eos_log_remove_sink(&log, probe_sink, &p);
    EXPECT_EQ_INT(0, p.depth);
    EXPECT_EQ_INT(0, p.bad);
}

/* ---- deferred mode -------------------------------------------------------------------------- */

TEST(deferred_queues_then_flushes_in_order_across_wrap)
{
    eos_log_t log;
    struct capture c;
    eos_log_record_t ring[3];
    setup(&log, &c);
    EXPECT_EQ_UINT(0, eos_log_flush(&log, EOS_LOG_FLUSH_ALL)); /* immediate mode */
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 3));
    EXPECT_EQ_UINT(0, eos_log_flush(&log, EOS_LOG_FLUSH_ALL)); /* empty */

    int next = 0;
    int expected = 0;
    for (int round = 0; round < 5; round++) {
        EOS_LOG_INFO_TO(&log, "d", "%d", next++);
        EOS_LOG_INFO_TO(&log, "d", "%d", next++);
        EXPECT_EQ_UINT(2, eos_log_pending(&log));
        EXPECT_EQ_INT(EOS_ERR_BUSY, eos_log_set_deferred(&log, NULL, 0));
        c.count = 0;
        EXPECT_EQ_UINT(0, eos_log_flush(&log, 0));
        EXPECT_EQ_UINT(1, eos_log_flush(&log, 1));
        EXPECT_EQ_UINT(1, eos_log_flush(&log, EOS_LOG_FLUSH_ALL));
        ASSERT_EQ_UINT(2, c.count);
        for (int i = 0; i < 2; i++) {
            char want[12];
            (void)snprintf(want, sizeof want, "%d", expected++);
            EXPECT_EQ_STR(want, c.rec[i].msg);
        }
    }
    EXPECT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, NULL, 0));
    c.count = 0;
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "immediate again");
    EXPECT_EQ_UINT(1, c.count);
}

TEST(full_ring_drops_newest_and_reports_once)
{
    eos_log_t log;
    struct capture c;
    eos_log_record_t ring[1];
    uint32_t now = 5;
    setup(&log, &c);
    ASSERT_EQ_INT(EOS_OK, eos_log_set_clock(&log, fixed_clock, &now));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 1));
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "kept");
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "lost 1");
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "lost 2");
    EXPECT_EQ_UINT(2, eos_log_dropped(&log));
    now = 9;
    EXPECT_EQ_UINT(1, eos_log_flush(&log, EOS_LOG_FLUSH_ALL)); /* the notice is not counted */
    ASSERT_EQ_UINT(2, c.count);
    EXPECT_EQ_STR("kept", c.rec[0].msg);
    EXPECT_EQ_STR("2 log record(s) dropped: ring full", c.rec[1].msg);
    EXPECT_EQ_STR("eos_log", c.rec[1].tag);
    EXPECT_EQ_INT(EOS_LOG_LEVEL_WARN, c.rec[1].level);
    EXPECT_EQ_UINT(9, c.rec[1].timestamp);
    c.count = 0;
    EXPECT_EQ_UINT(0, eos_log_flush(&log, EOS_LOG_FLUSH_ALL));
    EXPECT_EQ_UINT(0, c.count);
    EXPECT_EQ_UINT(2, eos_log_dropped(&log)); /* the total is not reset */

    log.dropped = UINT32_MAX; /* white box: the counter saturates */
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "kept");
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "d", NULL, 0, "lost");
    EXPECT_EQ_UINT(UINT32_MAX, eos_log_dropped(&log));
}

/* A clock that behaves like an interrupt arriving while the outer call is formatting. */
struct preempt {
    eos_log_t *log;
    struct capture *capture;
    int armed;
    size_t flushed_inside;
};

static uint32_t preempting_clock(void *ctx)
{
    struct preempt *p = ctx;
    if (p->armed) {
        p->armed = 0;
        eos_log_puts(p->log, EOS_LOG_LEVEL_ERROR, "isr", NULL, 0, "inner");
        p->flushed_inside = eos_log_flush(p->log, EOS_LOG_FLUSH_ALL);
    }
    return 0;
}

TEST(flush_stops_at_an_unfinished_record)
{
    eos_log_t log;
    struct capture c;
    eos_log_record_t ring[4];
    struct preempt p = {&log, &c, 1, 99};
    setup(&log, &c);
    ASSERT_EQ_INT(EOS_OK, eos_log_set_clock(&log, preempting_clock, &p));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 4));
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "main", NULL, 0, "outer");
    EXPECT_EQ_UINT(0, p.flushed_inside); /* "inner" is complete but behind "outer" */
    EXPECT_EQ_UINT(0, c.count);
    EXPECT_EQ_UINT(2, eos_log_flush(&log, EOS_LOG_FLUSH_ALL));
    EXPECT_EQ_STR("outer", c.rec[0].msg); /* order of reservation */
    EXPECT_EQ_STR("inner", c.rec[1].msg);
}

struct chatty_sink {
    eos_log_t *log;
    unsigned calls;
    size_t nested_flush;
};

static void chatty(const eos_log_record_t *rec, void *ctx)
{
    struct chatty_sink *s = ctx;
    (void)rec;
    s->calls++;
    s->nested_flush += eos_log_flush(s->log, EOS_LOG_FLUSH_ALL);
    eos_log_puts(s->log, EOS_LOG_LEVEL_INFO, "sink", NULL, 0, "from the sink");
}

TEST(sink_may_log_during_flush_and_flush_stays_bounded)
{
    eos_log_t log;
    eos_log_record_t ring[4];
    struct chatty_sink s = {&log, 0, 0};
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(&log, chatty, &s, EOS_LOG_LEVEL_TRACE));
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 4));
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "x", NULL, 0, "1");
    eos_log_puts(&log, EOS_LOG_LEVEL_INFO, "x", NULL, 0, "2");
    EXPECT_EQ_UINT(2, eos_log_flush(&log, EOS_LOG_FLUSH_ALL)); /* not the new ones */
    EXPECT_EQ_UINT(2, s.calls);
    EXPECT_EQ_UINT(0, s.nested_flush);
    EXPECT_EQ_UINT(2, eos_log_pending(&log));
}

/* Random operations against a model: a FIFO of sequence numbers plus a drop counter. */
TEST(deferred_random_against_model)
{
    enum { RING = 5 };
    static const char *const tags[] = {"a", "b", "c"};
    eos_log_t log;
    struct capture c;
    eos_log_record_t ring[RING];
    unsigned model[RING];
    size_t model_count = 0;
    uint32_t model_dropped = 0;
    uint32_t reported = 0;
    eos_log_level_t global = EOS_LOG_LEVEL_TRACE;
    int override[3] = {-1, -1, -1};
    uint32_t seed = 0x1234567u;
    unsigned seq = 0;

    setup(&log, &c);
    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, RING));
    for (int step = 0; step < 20000; step++) {
        seed = seed * 1664525u + 1013904223u;
        const unsigned op = (seed >> 24) % 10u;
        const unsigned t = (seed >> 16) % 3u;
        const eos_log_level_t level = (eos_log_level_t)((seed >> 8) % 6u);
        if (op == 0) {
            global = level;
            ASSERT_EQ_INT(EOS_OK, eos_log_set_level(&log, level));
        } else if (op == 1) {
            override[t] = level;
            ASSERT_EQ_INT(EOS_OK, eos_log_set_module_level(&log, tags[t], level));
        } else if (op == 2) {
            ASSERT_EQ_INT(override[t] < 0 ? EOS_ERR_NOT_FOUND : EOS_OK,
                          eos_log_clear_module_level(&log, tags[t]));
            override[t] = -1;
        } else if (op == 3) {
            const size_t max = (seed >> 4) % 4u;
            const size_t n = max < model_count ? max : model_count;
            c.count = 0;
            ASSERT_EQ_UINT(n, eos_log_flush(&log, max));
            const int notice = (max != 0) && (model_dropped != reported);
            ASSERT_EQ_UINT(n + (size_t)notice, c.count);
            if (notice) {
                reported = model_dropped;
            }
            for (size_t i = 0; i < n; i++) {
                char want[12];
                (void)snprintf(want, sizeof want, "%u", model[i]);
                ASSERT_EQ_STR(want, c.rec[i].msg);
            }
            memmove(model, model + n, (model_count - n) * sizeof model[0]);
            model_count -= n;
        } else {
            const int threshold = override[t] < 0 ? global : override[t];
            seq++;
            eos_log_write(&log, level, tags[t], NULL, 0, "%u", seq);
            if (level >= threshold) {
                if (model_count < RING) {
                    model[model_count++] = seq;
                } else {
                    model_dropped++;
                }
            }
        }
        ASSERT_EQ_UINT(model_count, eos_log_pending(&log));
        ASSERT_EQ_UINT(model_dropped, eos_log_dropped(&log));
    }
    EXPECT_TRUE(model_dropped > 0);
}

/* ---- hexdump and line formatting ------------------------------------------------------------ */

TEST(hexdump_lines)
{
    eos_log_t log;
    struct capture c;
    const unsigned char data[18] = {'E', 'O', 'S', ' ', 'l', 'o', 'g', 0,
                                    1,   2,   3,   4,   5,   6,   7,   8, 0x7F, '~'};
    setup(&log, &c);
    ASSERT_TRUE(EOS_LOG_MSG_MAX >= 80);
    eos_log_hexdump(&log, EOS_LOG_LEVEL_DEBUG, "h", data, sizeof data);
    ASSERT_EQ_UINT(2, c.count);
    EXPECT_EQ_STR("0000: 45 4f 53 20 6c 6f 67 00 01 02 03 04 05 06 07 08  |EOS log.........|",
                  c.rec[0].msg);
    EXPECT_EQ_STR("0010: 7f 7e                                            |.~|", c.rec[1].msg);
    EXPECT_EQ_UINT(strlen(c.rec[1].msg), c.rec[1].len);
    EXPECT_NULL(c.rec[1].file);
    EXPECT_EQ_INT(0, c.rec[1].flags);
}

static char last_dump_line[EOS_LOG_MSG_MAX];
static size_t dump_lines;

static void last_line_sink(const eos_log_record_t *rec, void *ctx)
{
    (void)ctx;
    memcpy(last_dump_line, rec->msg, sizeof last_dump_line);
    dump_lines++;
}

TEST(hexdump_wide_offsets_filtering_and_full_ring)
{
    static unsigned char big[0x10001];
    eos_log_t log;
    eos_log_record_t ring[2];
    ASSERT_EQ_INT(EOS_OK, eos_log_init(&log));
    ASSERT_EQ_INT(EOS_OK, eos_log_add_sink(&log, last_line_sink, NULL, EOS_LOG_LEVEL_INFO));
    dump_lines = 0;
    eos_log_hexdump(&log, EOS_LOG_LEVEL_DEBUG, "h", big, sizeof big);
    EXPECT_EQ_UINT(0, dump_lines);
    eos_log_hexdump(&log, EOS_LOG_LEVEL_INFO, "h", big, sizeof big);
    EXPECT_EQ_UINT(4097, dump_lines);
    EXPECT_TRUE(strncmp(last_dump_line, "00010000: 00 ", 13) == 0);

    ASSERT_EQ_INT(EOS_OK, eos_log_set_deferred(&log, ring, 2));
    eos_log_hexdump(&log, EOS_LOG_LEVEL_INFO, "h", big, 100);
    EXPECT_EQ_UINT(2, eos_log_pending(&log));
    EXPECT_EQ_UINT(1, eos_log_dropped(&log)); /* abandoned, counted once */
}

TEST(level_names)
{
    EXPECT_EQ_STR("TRACE", eos_log_level_name(EOS_LOG_LEVEL_TRACE));
    EXPECT_EQ_STR("FATAL", eos_log_level_name(EOS_LOG_LEVEL_FATAL));
    EXPECT_EQ_STR("OFF", eos_log_level_name(EOS_LOG_LEVEL_OFF));
    EXPECT_EQ_STR("?", eos_log_level_name(EOS_LOG_LEVEL_OFF + 1));
    EXPECT_EQ_STR("?", eos_log_level_name(255));
}

TEST(format_line_layout_and_cut_off)
{
    eos_log_record_t rec;
    char buf[2 * EOS_LOG_MSG_MAX];
    memset(&rec, 0, sizeof rec);
    rec.timestamp = 12034;
    rec.tag = "net";
    rec.file = "src/drivers/eth.c";
    rec.line = 118;
    rec.level = EOS_LOG_LEVEL_WARN;
    strcpy(rec.msg, "link down after 3 retries");
    const char *full = "[     12034] WARN  net: link down after 3 retries (eth.c:118)";
    EXPECT_EQ_UINT(strlen(full), eos_log_format_line(&rec, buf, sizeof buf));
    EXPECT_EQ_STR(full, buf);

    for (size_t cap = 1; cap <= strlen(full) + 1; cap++) {
        memset(buf, '#', sizeof buf);
        const size_t n = eos_log_format_line(&rec, buf, cap);
        ASSERT_EQ_UINT(cap - 1, n);
        ASSERT_TRUE(strncmp(buf, full, n) == 0 && buf[n] == '\0' && buf[cap] == '#');
    }

    rec.tag = "";
    rec.file = NULL;
    rec.timestamp = UINT32_MAX;
    rec.level = EOS_LOG_LEVEL_ERROR;
    (void)eos_log_format_line(&rec, buf, sizeof buf);
    EXPECT_EQ_STR("[4294967295] ERROR link down after 3 retries", buf);

    buf[0] = '#';
    EXPECT_EQ_UINT(0, eos_log_format_line(&rec, buf, 0));
    EXPECT_EQ_INT('#', buf[0]);
    EXPECT_EQ_UINT(0, eos_log_format_line(&rec, NULL, 10));
    EXPECT_EQ_UINT(0, eos_log_format_line(NULL, buf, sizeof buf));
    EXPECT_EQ_STR("", buf);
}

int main(void)
{
    RUN_TEST(argument_errors);
    RUN_TEST(null_and_out_of_range_logging_calls_do_nothing);
    RUN_TEST(record_carries_all_fields);
    RUN_TEST(truncation_boundaries);
    RUN_TEST(global_and_module_thresholds);
    RUN_TEST(module_table_full);
    RUN_TEST(sink_registration_order_levels_and_limits);
    RUN_TEST(compile_time_level_removes_calls_and_location);
    RUN_TEST(default_logger_is_silent_until_configured);
    RUN_TEST(lock_is_balanced_never_nested_and_released_during_flush);
    RUN_TEST(deferred_queues_then_flushes_in_order_across_wrap);
    RUN_TEST(full_ring_drops_newest_and_reports_once);
    RUN_TEST(flush_stops_at_an_unfinished_record);
    RUN_TEST(sink_may_log_during_flush_and_flush_stays_bounded);
    RUN_TEST(deferred_random_against_model);
    RUN_TEST(hexdump_lines);
    RUN_TEST(hexdump_wide_offsets_filtering_and_full_ring);
    RUN_TEST(level_names);
    RUN_TEST(format_line_layout_and_cut_off);
    return UTEST_REPORT();
}
