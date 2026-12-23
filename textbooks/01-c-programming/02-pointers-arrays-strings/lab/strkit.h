/**
 * @file strkit.h
 * @brief Lab 1.02 - four small string primitives with explicit lengths.
 *
 * This header is the specification. Do not change it; implement it in strkit.c.
 * No function here may allocate memory, and none may read or write a byte outside the
 * ranges its documentation names.
 */
#ifndef STRKIT_H
#define STRKIT_H

#include <stddef.h>
#include <stdint.h>

/** Status codes shared by the functions below. */
typedef enum {
    SK_OK = 0,
    SK_ERR_ARG,     /**< a required pointer is NULL, or a capacity is 0          */
    SK_ERR_EMPTY,   /**< no digits to convert                                     */
    SK_ERR_CHAR,    /**< a character that is not a digit of the number's base     */
    SK_ERR_RANGE,   /**< the value does not fit in uint32_t                       */
    SK_ERR_QUOTE,   /**< a double quote was opened and never closed               */
    SK_ERR_TOO_MANY /**< more arguments than the argv array can hold              */
} sk_status_t;

/**
 * Copy the NUL-terminated string `src` into the array `dst` of `dst_size` bytes.
 *
 * - At most `dst_size - 1` characters are copied, and `dst` is always NUL-terminated
 *   when `dst_size` > 0.
 * - Bytes of `dst` after the terminator are not modified (no padding).
 * - When `dst_size` is 0 nothing is written (and `dst` may be NULL).
 *
 * @return strlen(src). The copy was truncated if and only if the return value is
 *         greater than or equal to `dst_size`.
 */
size_t sk_copy(char *dst, size_t dst_size, const char *src);

/**
 * Convert the `len` characters starting at `s` to an unsigned 32-bit integer.
 * The text is NOT NUL-terminated: `s[len]` must never be read.
 *
 * Accepted forms (nothing else - no sign, no white space, no suffix):
 * - decimal: one or more of 0-9; leading zeros are allowed ("007" is 7)
 * - hexadecimal: "0x" or "0X" followed by one or more of 0-9, a-f, A-F
 *
 * @param out receives the value; written only when SK_OK is returned.
 * @retval SK_OK        the whole text was a number that fits in uint32_t
 * @retval SK_ERR_ARG   `out` is NULL, or `s` is NULL while `len` > 0
 * @retval SK_ERR_EMPTY `len` is 0, or the text is only "0x" / "0X"
 * @retval SK_ERR_CHAR  the text contains a character that is not a digit of its base
 * @retval SK_ERR_RANGE the value is greater than UINT32_MAX
 *
 * A text that has both an invalid character and too large a value may return either
 * SK_ERR_CHAR or SK_ERR_RANGE.
 */
sk_status_t sk_parse_u32(const char *s, size_t len, uint32_t *out);

/**
 * Find the entry of `table` whose characters are exactly the `len` characters at `s`.
 * `table` holds `n` pointers to NUL-terminated strings; `s` is NOT NUL-terminated.
 *
 * @return the index of the first matching entry, or -1 when none matches (also when
 *         `table` is NULL, or `s` is NULL while `len` > 0).
 */
int sk_lookup(const char *const table[], size_t n, const char *s, size_t len);

/**
 * Split a command line into arguments, in place, the way a shell fills argv.
 *
 * `line` is a NUL-terminated, writable string. Arguments are separated by one or more
 * blanks (space, tab, carriage return, newline). A double quote starts a quoted section
 * that runs to the next double quote; blanks inside it do not separate arguments. The
 * quote characters themselves are removed, and quoted and unquoted text that touch form
 * one argument: `say "hello world"` has two arguments, `a"b c"d` is the single argument
 * `ab cd`, and `""` is one empty argument.
 *
 * On SK_OK:
 * - `argv[0]` .. `argv[*argc - 1]` point into `line`; each is a NUL-terminated string
 * - `argv[*argc]` is NULL, so at most `argv_cap - 1` arguments are possible
 * - no byte outside the original string (its characters and its terminator) is written
 *
 * @param argv     array of `argv_cap` pointers supplied by the caller
 * @param argc     receives the number of arguments
 * @retval SK_OK           (an empty or all-blank line is SK_OK with `*argc` == 0)
 * @retval SK_ERR_ARG      a pointer is NULL or `argv_cap` is 0
 * @retval SK_ERR_QUOTE    a quoted section is not closed
 * @retval SK_ERR_TOO_MANY the line has more than `argv_cap - 1` arguments
 *
 * On SK_ERR_QUOTE and SK_ERR_TOO_MANY, `*argc` is 0 and `argv[0]` is NULL; the contents
 * of `line` are then unspecified.
 */
sk_status_t sk_split_args(char *line, char *argv[], size_t argv_cap, size_t *argc);

#endif /* STRKIT_H */
