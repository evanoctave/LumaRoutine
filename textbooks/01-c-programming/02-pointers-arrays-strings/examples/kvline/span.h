/**
 * @file span.h
 * @brief A (pointer, length) view of text, and a `key = value` line parser built on it.
 *
 * A span never owns memory and is never NUL-terminated: every function here is told how
 * many bytes it may touch and touches no others. That makes the code usable on text that
 * arrives in a receive buffer, a memory-mapped file or the middle of a larger string,
 * without copying it and without writing into it.
 *
 * No dynamic allocation; safe to use in firmware.
 */
#ifndef KVLINE_SPAN_H
#define KVLINE_SPAN_H

#include <stdbool.h>
#include <stddef.h>

/** A read-only view of `len` bytes starting at `ptr`. `ptr` may be NULL only if `len` is 0. */
typedef struct {
    const char *ptr;
    size_t      len;
} span_t;

/** Build a span from a pointer and a byte count. */
span_t span_make(const char *ptr, size_t len);

/** View a NUL-terminated string (the terminator is not part of the span). */
span_t span_from_cstr(const char *s);

/** Remove leading and trailing spaces, tabs and carriage returns. */
span_t span_trim(span_t s);

/** True when the span holds exactly the characters of the NUL-terminated string `lit`. */
bool span_eq_cstr(span_t s, const char *lit);

/**
 * Take the next line off the front of `*rest`.
 * Lines end with LF or CRLF; the last line may be unterminated. The terminator is consumed
 * and is not part of `*line`.
 * @return false when `*rest` is empty (nothing was taken).
 */
bool span_next_line(span_t *rest, span_t *line);

/**
 * Take the next blank-separated token off the front of `*rest`.
 * @return false when only blanks (or nothing) remained.
 */
bool span_next_token(span_t *rest, span_t *tok);

/**
 * Split `s` at the first occurrence of `sep`.
 * @return false (outputs untouched) when `sep` does not occur.
 */
bool span_cut(span_t s, char sep, span_t *before, span_t *after);

/**
 * Copy the span into `dst` as a NUL-terminated string.
 * All-or-nothing: there is no truncated result.
 * @return true if the characters and the terminator fitted in `dst_size` bytes;
 *         false otherwise, in which case `dst` is not modified.
 */
bool span_copy_cstr(span_t s, char *dst, size_t dst_size);

/** Result of span_to_long(). */
typedef enum {
    NUM_OK = 0,
    NUM_EMPTY,    /**< no characters                                   */
    NUM_BAD_CHAR, /**< not a number, or trailing characters after one  */
    NUM_RANGE,    /**< does not fit in a long                          */
    NUM_TOO_LONG  /**< more characters than any long could need        */
} num_status_t;

/**
 * Convert the whole span to a long.
 * @param base 0 (auto: decimal, 0x hex, leading-0 octal) or 2..36, as for strtol.
 * @param out  written only when NUM_OK is returned.
 */
num_status_t span_to_long(span_t s, int base, long *out);

/** Result of kv_parse_line(). */
typedef enum {
    KV_PAIR = 0,         /**< `*key` and `*value` are set                 */
    KV_BLANK,            /**< empty line or comment only                  */
    KV_ERR_NO_SEPARATOR, /**< text but no '='                             */
    KV_ERR_EMPTY_KEY,    /**< nothing before '='                          */
    KV_ERR_BAD_KEY       /**< key is not [A-Za-z_][A-Za-z0-9_]*           */
} kv_status_t;

/**
 * Parse one line of the form `key = value   # comment`.
 * `*key` and `*value` are views into `line` (nothing is copied) and are trimmed.
 * The value may be empty. `#` starts a comment anywhere on the line.
 */
kv_status_t kv_parse_line(span_t line, span_t *key, span_t *value);

/** Human-readable name of a kv_status_t, for diagnostics. */
const char *kv_status_name(kv_status_t st);

#endif /* KVLINE_SPAN_H */
