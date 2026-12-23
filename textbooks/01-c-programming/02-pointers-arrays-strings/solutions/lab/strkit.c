/*
 * strkit.c - reference solution for Lab 1.02. Read NOTES.md after your own attempt.
 */
#include "strkit.h"

#include <stdbool.h>
#include <string.h>

/* ------------------------------------------------------------------------------ sk_copy */

size_t sk_copy(char *dst, size_t dst_size, const char *src)
{
    size_t src_len = strlen(src);

    if (dst_size > 0) {
        /* Room for dst_size - 1 characters; copy whichever is smaller. */
        size_t n = (src_len < dst_size) ? src_len : dst_size - 1;

        memcpy(dst, src, n);
        dst[n] = '\0';
    }
    return src_len;
}

/* ------------------------------------------------------------------------- sk_parse_u32 */

/* Value of `c` as a digit, or -1. Written with ranges rather than <ctype.h> so that it
 * is independent of the locale and safe for negative char values. The three ranges are
 * contiguous in ASCII; '0'..'9' is contiguous in every C character set (C11 5.2.1p3). */
static int digit_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

sk_status_t sk_parse_u32(const char *s, size_t len, uint32_t *out)
{
    if (out == NULL || (s == NULL && len > 0)) {
        return SK_ERR_ARG;
    }

    uint32_t base = 10;
    size_t   i    = 0;

    /* `len >= 2` is checked before s[1] is read: s[1] exists only then. */
    if (len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        i    = 2;
    }
    if (i == len) {
        return SK_ERR_EMPTY; /* covers len == 0 and a bare "0x" */
    }

    uint32_t acc = 0;
    for (; i < len; i++) {
        int d = digit_value(s[i]);

        if (d < 0 || (uint32_t)d >= base) {
            return SK_ERR_CHAR;
        }
        /* Would acc * base + d exceed UINT32_MAX? Rearranged so that the test itself
         * cannot overflow:  acc * base + d > MAX  <=>  acc > (MAX - d) / base. */
        if (acc > (UINT32_MAX - (uint32_t)d) / base) {
            return SK_ERR_RANGE;
        }
        acc = acc * base + (uint32_t)d;
    }

    *out = acc;
    return SK_OK;
}

/* ---------------------------------------------------------------------------- sk_lookup */

int sk_lookup(const char *const table[], size_t n, const char *s, size_t len)
{
    if (table == NULL || (s == NULL && len > 0)) {
        return -1;
    }

    for (size_t i = 0; i < n; i++) {
        /* Equal means: same length AND same bytes. The length test comes first, so
         * memcmp never reads more than strlen(table[i]) bytes of the entry and exactly
         * len bytes of s. */
        if (strlen(table[i]) == len && (len == 0 || memcmp(table[i], s, len) == 0)) {
            return (int)i;
        }
    }
    return -1;
}

/* ------------------------------------------------------------------------ sk_split_args */

static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

sk_status_t sk_split_args(char *line, char *argv[], size_t argv_cap, size_t *argc)
{
    if (line == NULL || argv == NULL || argc == NULL || argv_cap == 0) {
        return SK_ERR_ARG;
    }

    /* r reads the original text, w writes the compacted arguments. Removing quotes only
     * ever makes the text shorter, so w <= r always holds: a write can never destroy a
     * character that has not been read yet. */
    const char *r     = line;
    char       *w     = line;
    size_t      count = 0;
    sk_status_t st    = SK_OK;

    for (;;) {
        while (is_blank(*r)) {
            r++;
        }
        if (*r == '\0') {
            break;
        }
        if (count + 1 >= argv_cap) { /* one slot must stay free for the NULL */
            st = SK_ERR_TOO_MANY;
            break;
        }
        argv[count++] = w;

        bool in_quotes = false;
        bool at_end    = false;
        for (;;) {
            char c = *r; /* read before any write: w may be the same address */

            if (c == '\0') {
                at_end = true;
                break;
            }
            r++;
            if (c == '"') {
                in_quotes = !in_quotes;
            } else if (!in_quotes && is_blank(c)) {
                break;
            } else {
                *w++ = c;
            }
        }
        if (in_quotes) {
            st = SK_ERR_QUOTE;
            break;
        }
        /* Terminate the argument. Either a blank was consumed (so w < r), or r is at
         * the original terminator (so w <= r, and writing '\0' there changes nothing
         * that is still to be read). */
        *w++ = '\0';
        if (at_end) {
            break;
        }
    }

    if (st != SK_OK) {
        count = 0;
    }
    argv[count] = NULL;
    *argc       = count;
    return st;
}
