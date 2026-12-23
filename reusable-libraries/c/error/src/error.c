/**
 * @file error.c
 * @brief Error trace (a ring of records) and printf-free formatting of a record.
 */
#include "eos/error.h"

#include <stdbool.h>

/* ---- trace ------------------------------------------------------------------------------ */

static bool trace_is_usable(const eos_error_trace_t *trace)
{
    return (trace != NULL) && (trace->records != NULL) && (trace->capacity > 0u);
}

eos_status_t eos_error_trace_init(eos_error_trace_t *trace, eos_error_record_t *storage,
                                  size_t capacity)
{
    if ((trace == NULL) || (storage == NULL) || (capacity == 0u)) {
        return EOS_ERR_ARG;
    }
    trace->records = storage;
    trace->capacity = capacity;
    trace->next = 0u;
    trace->count = 0u;
    trace->total = 0u;
    return EOS_OK;
}

eos_status_t eos_error_trace_push(eos_error_trace_t *trace, eos_status_t status, const char *file,
                                  uint32_t line, uint32_t context)
{
    if (!trace_is_usable(trace)) {
        return EOS_ERR_ARG;
    }
    eos_error_record_t *slot = &trace->records[trace->next];
    slot->file = file;
    slot->status = status;
    slot->line = line;
    slot->context = context;

    /* Compare-and-reset instead of '%': no division, which matters on cores without a divider. */
    trace->next++;
    if (trace->next == trace->capacity) {
        trace->next = 0u;
    }
    if (trace->count < trace->capacity) {
        trace->count++;
    }
    /* `total` is separate from the ring position so that saturating it cannot disturb the order. */
    if (trace->total != UINT32_MAX) {
        trace->total++;
    }
    return EOS_OK;
}

eos_status_t eos_error_note(eos_error_trace_t *trace, eos_status_t status, const char *file,
                            uint32_t line, uint32_t context)
{
    if (status != EOS_OK) {
        /* A missing or unusable trace must never turn into a second error on the error path. */
        (void)eos_error_trace_push(trace, status, file, line, context);
    }
    return status;
}

size_t eos_error_trace_count(const eos_error_trace_t *trace)
{
    return (trace != NULL) ? trace->count : 0u;
}

uint32_t eos_error_trace_total(const eos_error_trace_t *trace)
{
    return (trace != NULL) ? trace->total : 0u;
}

eos_status_t eos_error_trace_get(const eos_error_trace_t *trace, size_t index,
                                 eos_error_record_t *out)
{
    if ((trace == NULL) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (index >= trace->count) {
        return EOS_ERR_RANGE;
    }
    /* While the ring is still filling, nothing has been overwritten and the oldest record is in
     * slot 0. Once it is full, the oldest record is the one about to be overwritten: `next`. */
    size_t oldest = (trace->count < trace->capacity) ? 0u : trace->next;
    size_t slot = oldest + index;
    if (slot >= trace->capacity) {
        slot -= trace->capacity;
    }
    *out = trace->records[slot];
    return EOS_OK;
}

eos_status_t eos_error_trace_latest(const eos_error_trace_t *trace, eos_error_record_t *out)
{
    if ((trace == NULL) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (trace->count == 0u) {
        return EOS_ERR_EMPTY;
    }
    return eos_error_trace_get(trace, trace->count - 1u, out);
}

eos_status_t eos_error_trace_clear(eos_error_trace_t *trace)
{
    if (trace == NULL) {
        return EOS_ERR_ARG;
    }
    trace->next = 0u;
    trace->count = 0u;
    trace->total = 0u;
    return EOS_OK;
}

/* ---- formatting ------------------------------------------------------------------------- */

const char *eos_error_basename(const char *path)
{
    if (path == NULL) {
        return "?";
    }
    const char *base = path;
    for (const char *p = path; *p != '\0'; p++) {
        if ((*p == '/') || (*p == '\\')) {
            base = p + 1;
        }
    }
    return base;
}

/*
 * A bounded text writer: the few lines of snprintf that this file needs, without pulling a
 * printf implementation (several kilobytes on a microcontroller) into the image.
 * One byte is always kept in reserve for the terminating NUL.
 */
struct writer {
    char *buf;
    size_t size;
    size_t used;
    bool truncated;
};

static void put_char(struct writer *w, char c)
{
    if ((w->used + 1u) < w->size) {
        w->buf[w->used] = c;
        w->used++;
    } else {
        w->truncated = true;
    }
}

static void put_string(struct writer *w, const char *s)
{
    for (; *s != '\0'; s++) {
        put_char(w, *s);
    }
}

static void put_decimal(struct writer *w, uint32_t value)
{
    char digits[10]; /* UINT32_MAX has 10 decimal digits */
    size_t n = 0u;

    do { /* least significant digit first, then emit in reverse */
        digits[n] = (char)('0' + (char)(value % 10u));
        n++;
        value /= 10u;
    } while (value != 0u);
    while (n > 0u) {
        n--;
        put_char(w, digits[n]);
    }
}

static void put_hex32(struct writer *w, uint32_t value)
{
    static const char hex[] = "0123456789ABCDEF";

    for (unsigned shift = 32u; shift > 0u; shift -= 4u) {
        put_char(w, hex[(value >> (shift - 4u)) & 0xFu]);
    }
}

eos_status_t eos_error_format(const eos_error_record_t *record, char *buf, size_t buf_size)
{
    if ((record == NULL) || (buf == NULL) || (buf_size == 0u)) {
        return EOS_ERR_ARG;
    }
    struct writer w = {.buf = buf, .size = buf_size, .used = 0u, .truncated = false};

    put_string(&w, eos_status_name(record->status));
    put_string(&w, " at ");
    put_string(&w, eos_error_basename(record->file));
    put_char(&w, ':');
    put_decimal(&w, record->line);
    put_string(&w, " ctx=0x");
    put_hex32(&w, record->context);
    buf[w.used] = '\0';

    return w.truncated ? EOS_ERR_OVERFLOW : EOS_OK;
}
