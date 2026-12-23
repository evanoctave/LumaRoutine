/*
 * span.c - implementation of span.h.
 *
 * Invariant relied on everywhere: for a span s, the bytes s.ptr[0] .. s.ptr[s.len - 1]
 * are readable, and no byte outside that range is ever read.
 */
#include "span.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Blank characters inside a line. The newline is handled by span_next_line(). A local
 * predicate avoids <ctype.h>, whose functions are undefined for negative char values. */
static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static bool is_key_start(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_key_char(char c)
{
    return is_key_start(c) || (c >= '0' && c <= '9');
}

span_t span_make(const char *ptr, size_t len)
{
    span_t s = {ptr, len};
    return s;
}

span_t span_from_cstr(const char *s)
{
    return span_make(s, strlen(s));
}

span_t span_trim(span_t s)
{
    while (s.len > 0 && is_blank(s.ptr[0])) {
        s.ptr++;
        s.len--;
    }
    while (s.len > 0 && is_blank(s.ptr[s.len - 1])) {
        s.len--;
    }
    return s;
}

bool span_eq_cstr(span_t s, const char *lit)
{
    size_t n = strlen(lit);

    /* Lengths first: memcmp alone would accept "baud" for "baudrate" or read past s. */
    return s.len == n && (n == 0 || memcmp(s.ptr, lit, n) == 0);
}

bool span_next_line(span_t *rest, span_t *line)
{
    if (rest->len == 0) {
        return false;
    }

    const char *nl       = memchr(rest->ptr, '\n', rest->len);
    size_t      line_len = (nl != NULL) ? (size_t)(nl - rest->ptr) : rest->len;
    size_t      consumed = (nl != NULL) ? line_len + 1 : line_len;

    *line = span_make(rest->ptr, line_len);
    if (line->len > 0 && line->ptr[line->len - 1] == '\r') {
        line->len--; /* CRLF line ending */
    }

    rest->ptr += consumed; /* at most one past the last byte: still a valid pointer */
    rest->len -= consumed;
    return true;
}

bool span_next_token(span_t *rest, span_t *tok)
{
    span_t s = *rest;

    while (s.len > 0 && is_blank(s.ptr[0])) {
        s.ptr++;
        s.len--;
    }
    if (s.len == 0) {
        *rest = s;
        return false;
    }

    size_t n = 0;
    while (n < s.len && !is_blank(s.ptr[n])) {
        n++;
    }
    *tok  = span_make(s.ptr, n);
    *rest = span_make(s.ptr + n, s.len - n);
    return true;
}

bool span_cut(span_t s, char sep, span_t *before, span_t *after)
{
    if (s.len == 0) {
        return false;
    }

    const char *hit = memchr(s.ptr, sep, s.len);
    if (hit == NULL) {
        return false;
    }

    size_t idx = (size_t)(hit - s.ptr);
    *before    = span_make(s.ptr, idx);
    *after     = span_make(hit + 1, s.len - idx - 1);
    return true;
}

bool span_copy_cstr(span_t s, char *dst, size_t dst_size)
{
    /* All-or-nothing: decide whether it fits BEFORE writing anything, so that a failed
     * copy cannot destroy a good value already stored in dst. */
    if (s.len >= dst_size) { /* need s.len bytes plus one for the terminator */
        return false;
    }
    if (s.len > 0) {
        memcpy(dst, s.ptr, s.len);
    }
    dst[s.len] = '\0';
    return true;
}

num_status_t span_to_long(span_t s, int base, long *out)
{
    /* strtol needs a terminated string and a span has no terminator, so the digits are
     * copied into a small local buffer first. 80 characters is more than any 64-bit
     * value needs even in base 2 with a sign. */
    char buf[80];

    if (s.len == 0) {
        return NUM_EMPTY;
    }
    if (s.len >= sizeof buf) {
        return NUM_TOO_LONG;
    }
    if (is_blank(s.ptr[0]) || s.ptr[0] == '\n') {
        return NUM_BAD_CHAR; /* strtol would silently skip leading white space */
    }
    memcpy(buf, s.ptr, s.len);
    buf[s.len] = '\0';

    char *end = NULL;
    errno     = 0;
    long v    = strtol(buf, &end, base);

    /* Comparing against buf + s.len (rather than testing *end == '\0') also rejects a
     * span with an embedded NUL such as "12\0junk". It covers "no digits" too, since
     * then end == buf and s.len > 0. */
    if (end != buf + s.len) {
        return NUM_BAD_CHAR;
    }
    if (errno == ERANGE) {
        return NUM_RANGE;
    }
    *out = v;
    return NUM_OK;
}

kv_status_t kv_parse_line(span_t line, span_t *key, span_t *value)
{
    span_t code;
    span_t comment;

    /* Drop the comment, if any. */
    if (span_cut(line, '#', &code, &comment)) {
        line = code;
    }
    line = span_trim(line);
    if (line.len == 0) {
        return KV_BLANK;
    }

    span_t k;
    span_t v;
    if (!span_cut(line, '=', &k, &v)) {
        return KV_ERR_NO_SEPARATOR;
    }
    k = span_trim(k);
    v = span_trim(v);

    if (k.len == 0) {
        return KV_ERR_EMPTY_KEY;
    }
    if (!is_key_start(k.ptr[0])) {
        return KV_ERR_BAD_KEY;
    }
    for (size_t i = 1; i < k.len; i++) {
        if (!is_key_char(k.ptr[i])) {
            return KV_ERR_BAD_KEY;
        }
    }

    *key   = k;
    *value = v;
    return KV_PAIR;
}

const char *kv_status_name(kv_status_t st)
{
    static const char *const names[] = {
        [KV_PAIR]             = "pair",
        [KV_BLANK]            = "blank",
        [KV_ERR_NO_SEPARATOR] = "error: no '='",
        [KV_ERR_EMPTY_KEY]    = "error: empty key",
        [KV_ERR_BAD_KEY]      = "error: bad key",
    };

    if ((size_t)st >= sizeof names / sizeof names[0]) {
        return "error: unknown status";
    }
    return names[st];
}
