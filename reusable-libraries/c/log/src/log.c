/**
 * @file log.c
 * @brief Implementation of eos_log. The public contract is in eos/log.h.
 *
 * Every record, whatever its origin (printf call, ready-made string, hexdump line), goes through
 * one function, submit(). It differs between callers only in how the message text is produced,
 * which is passed in as a small "fill" function.
 *
 * Locking rules, which every function here follows:
 *  - logger state is read and written only between lock_log() and unlock_log();
 *  - the lock is never taken twice by one call chain (so it need not be recursive);
 *  - the clock callback and the message formatting run outside the lock;
 *  - sinks run under the lock in immediate mode and outside it during a flush.
 */
#include "eos/log.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Internal record flag: the slot is reserved but its writer has not finished it. */
#define FLAG_PENDING 0x80u

/* Hexdump layout. A 16-byte line needs 78 bytes, an 8-byte line 46. */
#define HEX_BYTES_PER_LINE ((EOS_LOG_MSG_MAX >= 80) ? 16u : 8u)

typedef enum submit_result {
    SUBMIT_DONE,     /* delivered or queued */
    SUBMIT_FILTERED, /* no sink wants it */
    SUBMIT_DROPPED   /* deferred ring full */
} submit_result_t;

/* Writes the message into rec->msg and rec->len. Returns true when it had to truncate. */
typedef bool (*fill_fn)(eos_log_record_t *rec, void *arg);

/* ---- locking and filtering ----------------------------------------------------------------- */

static void lock_log(const eos_log_t *log)
{
    if (log->lock != NULL) {
        log->lock(log->lock_ctx);
    }
}

static void unlock_log(const eos_log_t *log)
{
    if (log->unlock != NULL) {
        log->unlock(log->lock_ctx);
    }
}

/* Index of the override for `tag`, or module_count when there is none. Caller holds the lock. */
static size_t find_module(const eos_log_t *log, const char *tag)
{
    size_t i = 0;
    while ((i < log->module_count) && (strcmp(log->modules[i].tag, tag) != 0)) {
        i++;
    }
    return i;
}

/* Caller holds the lock. */
static eos_log_level_t threshold_locked(const eos_log_t *log, const char *tag)
{
    const size_t i = find_module(log, tag);
    return (i < log->module_count) ? log->modules[i].level : log->level;
}

/* Would a record pass the logger threshold AND at least one sink? Caller holds the lock. */
static bool wanted_locked(const eos_log_t *log, eos_log_level_t level, const char *tag)
{
    if (level < threshold_locked(log, tag)) {
        return false;
    }
    for (size_t i = 0; i < log->sink_count; i++) {
        if (level >= log->sinks[i].min_level) {
            return true;
        }
    }
    return false;
}

static void deliver(const eos_log_sink_t *sinks, size_t count, const eos_log_record_t *rec)
{
    for (size_t i = 0; i < count; i++) {
        if (rec->level >= sinks[i].min_level) {
            sinks[i].fn(rec, sinks[i].ctx);
        }
    }
}

/* ---- the common path ----------------------------------------------------------------------- */

static void set_header(eos_log_record_t *rec, eos_log_level_t level, const char *tag,
                       const char *file, int line, uint32_t timestamp)
{
    rec->timestamp = timestamp;
    rec->tag = tag;
    rec->file = file;
    rec->line = ((file != NULL) && (line > 0)) ? (uint32_t)line : 0u;
    rec->level = level;
}

/* Claim the next ring slot. Returns NULL, and counts the loss, when the ring is full. Caller
 * holds the lock. The slot belongs to the caller until it clears FLAG_PENDING. */
static eos_log_record_t *reserve_locked(eos_log_t *log)
{
    if (log->ring_count == log->ring_capacity) {
        if (log->dropped != UINT32_MAX) {
            log->dropped++;
        }
        return NULL;
    }
    eos_log_record_t *slot = &log->ring[log->ring_head];
    slot->flags = FLAG_PENDING;
    log->ring_head = (log->ring_head + 1u) % log->ring_capacity;
    log->ring_count++;
    return slot;
}

static submit_result_t submit(eos_log_t *log, eos_log_level_t level, const char *tag,
                              const char *file, int line, fill_fn fill, void *arg)
{
    lock_log(log);
    if (!wanted_locked(log, level, tag)) {
        unlock_log(log);
        return SUBMIT_FILTERED;
    }
    const bool deferred = (log->ring != NULL);
    eos_log_record_t *slot = NULL;
    if (deferred) {
        slot = reserve_locked(log);
        if (slot == NULL) {
            unlock_log(log);
            return SUBMIT_DROPPED;
        }
    }
    const eos_log_time_fn now = log->now;
    void *const now_ctx = log->now_ctx;
    unlock_log(log);

    /* Everything slow happens here, outside the critical section. */
    eos_log_record_t local; /* used in immediate mode only */
    eos_log_record_t *rec = deferred ? slot : &local;
    set_header(rec, level, tag, file, line, (now != NULL) ? now(now_ctx) : 0u);
    const uint8_t flags = fill(rec, arg) ? (uint8_t)EOS_LOG_FLAG_TRUNCATED : (uint8_t)0u;

    lock_log(log);
    rec->flags = flags; /* for a ring slot this is the "commit": FLAG_PENDING goes away */
    if (!deferred) {
        deliver(log->sinks, log->sink_count, rec);
    }
    unlock_log(log);
    return SUBMIT_DONE;
}

/* ---- message producers --------------------------------------------------------------------- */

/* Replace the end of a full message with "..." so a reader can see that text is missing. */
static void mark_truncated(eos_log_record_t *rec)
{
    memcpy(&rec->msg[EOS_LOG_MSG_MAX - 4], "...", 4); /* three dots and the NUL */
    rec->len = (uint16_t)(EOS_LOG_MSG_MAX - 1);
}

struct format_args {
    const char *fmt;
    va_list ap;
};

static bool fill_format(eos_log_record_t *rec, void *arg)
{
    struct format_args *f = arg;
    const int n = vsnprintf(rec->msg, sizeof rec->msg, f->fmt, f->ap);
    if (n < 0) { /* encoding error: say so instead of emitting indeterminate bytes */
        static const char text[] = "(format error)";
        memcpy(rec->msg, text, sizeof text);
        rec->len = (uint16_t)(sizeof text - 1u);
        return false;
    }
    if ((size_t)n >= sizeof rec->msg) {
        mark_truncated(rec);
        return true;
    }
    rec->len = (uint16_t)n;
    return false;
}

static bool fill_string(eos_log_record_t *rec, void *arg)
{
    const char *const *src = arg;
    const char *s = *src;
    size_t n = 0;
    /* Deliberately not strlen(): the cost must stay bounded however long the input is. */
    while ((n < (sizeof rec->msg - 1u)) && (s[n] != '\0')) {
        rec->msg[n] = s[n];
        n++;
    }
    rec->msg[n] = '\0';
    rec->len = (uint16_t)n;
    if (s[n] != '\0') {
        mark_truncated(rec);
        return true;
    }
    return false;
}

/* ---- bounded text building (hexdump, format_line, drop notice) ----------------------------- */

struct text {
    char *buf;
    size_t cap; /* > 0 */
    size_t len; /* < cap */
};

static void put_char(struct text *t, char c)
{
    if ((t->len + 1u) < t->cap) {
        t->buf[t->len++] = c;
        t->buf[t->len] = '\0';
    }
}

static void put_str(struct text *t, const char *s)
{
    while (*s != '\0') {
        put_char(t, *s++);
    }
}

/* Decimal, right-aligned in at least `width` columns. */
static void put_u32(struct text *t, uint32_t value, unsigned width)
{
    char digits[10]; /* UINT32_MAX has 10 digits */
    unsigned n = 0;
    do {
        digits[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    for (unsigned i = n; i < width; i++) {
        put_char(t, ' ');
    }
    while (n > 0u) {
        put_char(t, digits[--n]);
    }
}

static void put_hex(struct text *t, uint32_t value, unsigned digits)
{
    static const char hex[] = "0123456789abcdef";
    while (digits > 0u) {
        digits--;
        put_char(t, hex[(value >> (4u * digits)) & 0xFu]);
    }
}

struct hex_line {
    const uint8_t *bytes;
    size_t offset;
    size_t count; /* 1 .. HEX_BYTES_PER_LINE */
};

static bool fill_hex(eos_log_record_t *rec, void *arg)
{
    const struct hex_line *h = arg;
    struct text t = {rec->msg, sizeof rec->msg, 0};
    const uint32_t offset = (uint32_t)h->offset; /* low 32 bits */

    put_hex(&t, offset, (offset > 0xFFFFu) ? 8u : 4u);
    put_char(&t, ':');
    for (size_t i = 0; i < HEX_BYTES_PER_LINE; i++) {
        put_char(&t, ' ');
        if (i < h->count) {
            put_hex(&t, h->bytes[i], 2u);
        } else {
            put_str(&t, "  "); /* keep the ASCII column aligned on a short last line */
        }
    }
    put_str(&t, "  |");
    for (size_t i = 0; i < h->count; i++) {
        const uint8_t b = h->bytes[i];
        put_char(&t, ((b >= 0x20u) && (b <= 0x7Eu)) ? (char)b : '.');
    }
    put_char(&t, '|');
    rec->len = (uint16_t)t.len;
    return false;
}

/* ---- setup --------------------------------------------------------------------------------- */

eos_status_t eos_log_init(eos_log_t *log)
{
    if (log == NULL) {
        return EOS_ERR_ARG;
    }
    memset(log, 0, sizeof *log);
    return EOS_OK;
}

eos_log_t *eos_log_default(void)
{
    static eos_log_t instance; /* zero-initialised: valid and silent */
    return &instance;
}

eos_status_t eos_log_set_clock(eos_log_t *log, eos_log_time_fn now, void *ctx)
{
    if (log == NULL) {
        return EOS_ERR_ARG;
    }
    lock_log(log);
    log->now = now;
    log->now_ctx = ctx;
    unlock_log(log);
    return EOS_OK;
}

eos_status_t eos_log_set_lock(eos_log_t *log, eos_log_lock_fn lock, eos_log_lock_fn unlock,
                              void *ctx)
{
    if ((log == NULL) || ((lock == NULL) != (unlock == NULL))) {
        return EOS_ERR_ARG;
    }
    log->lock = lock;
    log->unlock = unlock;
    log->lock_ctx = ctx;
    return EOS_OK;
}

/* ---- runtime filtering --------------------------------------------------------------------- */

eos_status_t eos_log_set_level(eos_log_t *log, eos_log_level_t level)
{
    if ((log == NULL) || (level > EOS_LOG_LEVEL_OFF)) {
        return EOS_ERR_ARG;
    }
    lock_log(log);
    log->level = level;
    unlock_log(log);
    return EOS_OK;
}

eos_log_level_t eos_log_get_level(const eos_log_t *log)
{
    if (log == NULL) {
        return EOS_LOG_LEVEL_OFF;
    }
    lock_log(log);
    const eos_log_level_t level = log->level;
    unlock_log(log);
    return level;
}

eos_status_t eos_log_set_module_level(eos_log_t *log, const char *tag, eos_log_level_t level)
{
    if ((log == NULL) || (tag == NULL) || (level > EOS_LOG_LEVEL_OFF)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_OK;
    lock_log(log);
    const size_t i = find_module(log, tag);
    if (i == EOS_LOG_MAX_MODULES) {
        st = EOS_ERR_FULL;
    } else {
        log->modules[i].tag = tag;
        log->modules[i].level = level;
        if (i == log->module_count) {
            log->module_count++;
        }
    }
    unlock_log(log);
    return st;
}

eos_status_t eos_log_clear_module_level(eos_log_t *log, const char *tag)
{
    if ((log == NULL) || (tag == NULL)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_ERR_NOT_FOUND;
    lock_log(log);
    const size_t i = find_module(log, tag);
    if (i < log->module_count) {
        /* Order does not matter here: move the last entry into the hole. */
        log->modules[i] = log->modules[--log->module_count];
        st = EOS_OK;
    }
    unlock_log(log);
    return st;
}

eos_log_level_t eos_log_module_level(const eos_log_t *log, const char *tag)
{
    if (log == NULL) {
        return EOS_LOG_LEVEL_OFF;
    }
    lock_log(log);
    const eos_log_level_t level = threshold_locked(log, (tag != NULL) ? tag : "");
    unlock_log(log);
    return level;
}

bool eos_log_enabled(const eos_log_t *log, eos_log_level_t level, const char *tag)
{
    if ((log == NULL) || (level > EOS_LOG_LEVEL_FATAL)) {
        return false;
    }
    lock_log(log);
    const bool wanted = wanted_locked(log, level, (tag != NULL) ? tag : "");
    unlock_log(log);
    return wanted;
}

/* ---- sinks --------------------------------------------------------------------------------- */

/* Index of (fn, ctx), or sink_count when not registered. Caller holds the lock. */
static size_t find_sink(const eos_log_t *log, eos_log_sink_fn fn, const void *ctx)
{
    size_t i = 0;
    while ((i < log->sink_count) && ((log->sinks[i].fn != fn) || (log->sinks[i].ctx != ctx))) {
        i++;
    }
    return i;
}

eos_status_t eos_log_add_sink(eos_log_t *log, eos_log_sink_fn fn, void *ctx,
                              eos_log_level_t min_level)
{
    if ((log == NULL) || (fn == NULL) || (min_level > EOS_LOG_LEVEL_OFF)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_OK;
    lock_log(log);
    if (find_sink(log, fn, ctx) < log->sink_count) {
        st = EOS_ERR_EXISTS;
    } else if (log->sink_count == EOS_LOG_MAX_SINKS) {
        st = EOS_ERR_FULL;
    } else {
        eos_log_sink_t *sink = &log->sinks[log->sink_count++];
        sink->fn = fn;
        sink->ctx = ctx;
        sink->min_level = min_level;
    }
    unlock_log(log);
    return st;
}

eos_status_t eos_log_remove_sink(eos_log_t *log, eos_log_sink_fn fn, void *ctx)
{
    if ((log == NULL) || (fn == NULL)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_ERR_NOT_FOUND;
    lock_log(log);
    size_t i = find_sink(log, fn, ctx);
    if (i < log->sink_count) {
        /* Shift instead of swapping: sinks are called in registration order. */
        for (; (i + 1u) < log->sink_count; i++) {
            log->sinks[i] = log->sinks[i + 1u];
        }
        log->sink_count--;
        st = EOS_OK;
    }
    unlock_log(log);
    return st;
}

eos_status_t eos_log_set_sink_level(eos_log_t *log, eos_log_sink_fn fn, void *ctx,
                                    eos_log_level_t min_level)
{
    if ((log == NULL) || (fn == NULL) || (min_level > EOS_LOG_LEVEL_OFF)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_ERR_NOT_FOUND;
    lock_log(log);
    const size_t i = find_sink(log, fn, ctx);
    if (i < log->sink_count) {
        log->sinks[i].min_level = min_level;
        st = EOS_OK;
    }
    unlock_log(log);
    return st;
}

/* ---- deferred mode ------------------------------------------------------------------------- */

eos_status_t eos_log_set_deferred(eos_log_t *log, eos_log_record_t *ring, size_t capacity)
{
    if ((log == NULL) || ((ring == NULL) != (capacity == 0u))) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = EOS_OK;
    lock_log(log);
    if (log->ring_count != 0u) {
        st = EOS_ERR_BUSY;
    } else {
        log->ring = ring;
        log->ring_capacity = capacity;
        log->ring_head = 0;
        log->ring_tail = 0;
    }
    unlock_log(log);
    return st;
}

/* Deliver the oldest record if its writer has finished it. */
static bool flush_one(eos_log_t *log)
{
    eos_log_sink_t sinks[EOS_LOG_MAX_SINKS];

    lock_log(log);
    if ((log->ring_count == 0u) || ((log->ring[log->ring_tail].flags & FLAG_PENDING) != 0u)) {
        unlock_log(log);
        return false;
    }
    /* The slot stays counted while the sinks read it, so no writer can reuse it. */
    const eos_log_record_t *rec = &log->ring[log->ring_tail];
    const size_t sink_count = log->sink_count;
    memcpy(sinks, log->sinks, sizeof sinks);
    unlock_log(log);

    deliver(sinks, sink_count, rec);

    lock_log(log);
    assert(log->ring_count > 0u);
    log->ring_tail = (log->ring_tail + 1u) % log->ring_capacity;
    log->ring_count--;
    unlock_log(log);
    return true;
}

static void report_drops(eos_log_t *log)
{
    eos_log_sink_t sinks[EOS_LOG_MAX_SINKS];

    lock_log(log);
    const uint32_t lost = log->dropped - log->dropped_reported;
    log->dropped_reported = log->dropped;
    const size_t sink_count = log->sink_count;
    memcpy(sinks, log->sinks, sizeof sinks);
    const eos_log_time_fn now = log->now;
    void *const now_ctx = log->now_ctx;
    unlock_log(log);

    if (lost == 0u) {
        return;
    }
    eos_log_record_t rec;
    set_header(&rec, EOS_LOG_LEVEL_WARN, "eos_log", NULL, 0, (now != NULL) ? now(now_ctx) : 0u);
    rec.flags = 0u;
    struct text t = {rec.msg, sizeof rec.msg, 0};
    put_u32(&t, lost, 0u);
    put_str(&t, " log record(s) dropped: ring full");
    rec.len = (uint16_t)t.len;
    deliver(sinks, sink_count, &rec);
}

size_t eos_log_flush(eos_log_t *log, size_t max_records)
{
    if ((log == NULL) || (max_records == 0u)) {
        return 0u;
    }
    lock_log(log);
    /* `flushing` stops a sink that calls flush from delivering the current record again. */
    if ((log->ring == NULL) || log->flushing) {
        unlock_log(log);
        return 0u;
    }
    log->flushing = true;
    const size_t waiting = log->ring_count; /* snapshot: bounds the work of this call */
    unlock_log(log);

    const size_t limit = (waiting < max_records) ? waiting : max_records;
    size_t delivered = 0;
    while ((delivered < limit) && flush_one(log)) {
        delivered++;
    }
    report_drops(log);

    lock_log(log);
    log->flushing = false;
    unlock_log(log);
    return delivered;
}

size_t eos_log_pending(const eos_log_t *log)
{
    if (log == NULL) {
        return 0u;
    }
    lock_log(log);
    const size_t n = log->ring_count;
    unlock_log(log);
    return n;
}

uint32_t eos_log_dropped(const eos_log_t *log)
{
    if (log == NULL) {
        return 0u;
    }
    lock_log(log);
    const uint32_t n = log->dropped;
    unlock_log(log);
    return n;
}

/* ---- logging calls ------------------------------------------------------------------------- */

void eos_log_vwrite(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                    int line, const char *fmt, va_list ap)
{
    if ((log == NULL) || (fmt == NULL) || (level > EOS_LOG_LEVEL_FATAL)) {
        return;
    }
    struct format_args args;
    args.fmt = fmt;
    va_copy(args.ap, ap);
    (void)submit(log, level, (tag != NULL) ? tag : "", file, line, fill_format, &args);
    va_end(args.ap);
}

void eos_log_write(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                   int line, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    eos_log_vwrite(log, level, tag, file, line, fmt, ap);
    va_end(ap);
}

void eos_log_puts(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                  int line, const char *msg)
{
    if ((log == NULL) || (msg == NULL) || (level > EOS_LOG_LEVEL_FATAL)) {
        return;
    }
    (void)submit(log, level, (tag != NULL) ? tag : "", file, line, fill_string, &msg);
}

void eos_log_hexdump(eos_log_t *log, eos_log_level_t level, const char *tag, const void *data,
                     size_t len)
{
    if ((log == NULL) || (data == NULL) || (level > EOS_LOG_LEVEL_FATAL)) {
        return;
    }
    const uint8_t *bytes = data;
    for (size_t offset = 0; offset < len;) {
        const size_t left = len - offset;
        struct hex_line h = {&bytes[offset], offset,
                             (left < HEX_BYTES_PER_LINE) ? left : HEX_BYTES_PER_LINE};
        /* Stop on "filtered" (the rest would be too) and on "ring full". */
        if (submit(log, level, (tag != NULL) ? tag : "", NULL, 0, fill_hex, &h) != SUBMIT_DONE) {
            return;
        }
        offset += h.count;
    }
}

/* ---- helpers for sinks --------------------------------------------------------------------- */

const char *eos_log_level_name(eos_log_level_t level)
{
    static const char *const names[] = {"TRACE", "DEBUG", "INFO", "WARN",
                                        "ERROR", "FATAL", "OFF"};
    return (level <= EOS_LOG_LEVEL_OFF) ? names[level] : "?";
}

static const char *base_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++) {
        if ((*p == '/') || (*p == '\\')) {
            name = p + 1;
        }
    }
    return name;
}

size_t eos_log_format_line(const eos_log_record_t *rec, char *buf, size_t cap)
{
    if ((buf == NULL) || (cap == 0u)) {
        return 0u;
    }
    buf[0] = '\0';
    if (rec == NULL) {
        return 0u;
    }
    struct text t = {buf, cap, 0};
    put_char(&t, '[');
    put_u32(&t, rec->timestamp, 10u);
    put_str(&t, "] ");
    const char *level = eos_log_level_name(rec->level);
    put_str(&t, level);
    for (size_t i = strlen(level); i < 6u; i++) {
        put_char(&t, ' ');
    }
    if ((rec->tag != NULL) && (rec->tag[0] != '\0')) {
        put_str(&t, rec->tag);
        put_str(&t, ": ");
    }
    put_str(&t, rec->msg);
    if (rec->file != NULL) {
        put_str(&t, " (");
        put_str(&t, base_name(rec->file));
        put_char(&t, ':');
        put_u32(&t, rec->line, 0u);
        put_char(&t, ')');
    }
    return t.len;
}
