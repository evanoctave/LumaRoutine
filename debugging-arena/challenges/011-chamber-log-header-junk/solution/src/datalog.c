/* datalog.c - channel table and CSV formatting. See include/datalog.h for the contract. */
#include "datalog.h"

#include <string.h>

/* ---- bounded string builder ------------------------------------------------------------ */

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
    int    truncated;
} sbuf_t;

static void sb_init(sbuf_t *sb, char *buf, size_t cap)
{
    sb->buf = buf;
    sb->cap = cap;
    sb->len = 0;
    sb->truncated = 0;
    buf[0] = '\0';
}

static void sb_putc(sbuf_t *sb, char c)
{
    if (sb->len + 1 < sb->cap) {
        sb->buf[sb->len++] = c;
        sb->buf[sb->len] = '\0';
    } else {
        sb->truncated = 1;
    }
}

static void sb_puts(sbuf_t *sb, const char *s)
{
    while (*s != '\0') {
        sb_putc(sb, *s++);
    }
}

static void sb_put_u64(sbuf_t *sb, uint64_t v, unsigned min_digits)
{
    char   tmp[20];
    size_t n = 0;

    do {
        tmp[n++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n < min_digits && n < sizeof tmp) {
        tmp[n++] = '0';
    }
    while (n > 0) {
        sb_putc(sb, tmp[--n]);
    }
}

/* Print a value given in 1/1000 with `decimals` digits, rounded half away from zero. */
static void sb_put_milli(sbuf_t *sb, int64_t milli, unsigned decimals)
{
    static const uint32_t step[DL_MAX_DECIMALS + 1] = { 1000u, 100u, 10u, 1u };
    uint64_t mag = (milli < 0) ? (uint64_t)(-milli) : (uint64_t)milli;
    uint64_t units = (mag + step[decimals] / 2u) / step[decimals];   /* in 10^-decimals */
    uint64_t pow10 = 1000u / step[decimals];

    if (milli < 0 && units != 0u) {
        sb_putc(sb, '-');
    }
    sb_put_u64(sb, units / pow10, 1);
    if (decimals > 0u) {
        sb_putc(sb, '.');
        sb_put_u64(sb, units % pow10, decimals);
    }
}

/* ---- channel table --------------------------------------------------------------------- */

static int name_is_legal(const char *name)
{
    if (name[0] == '\0') {
        return 0;
    }
    for (const char *p = name; *p != '\0'; p++) {
        char c = *p;
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

void dl_init(datalog_t *dl)
{
    memset(dl, 0, sizeof *dl);
}

int dl_add_channel(datalog_t *dl, const char *name, const char *unit,
                   int32_t scale_micro, int32_t offset_milli, uint8_t decimals)
{
    if (dl == NULL || name == NULL || unit == NULL) {
        return DL_ERR_ARG;
    }
    if (!name_is_legal(name) || scale_micro == 0 || decimals > DL_MAX_DECIMALS) {
        return DL_ERR_ARG;
    }
    if (dl->rows_written != 0u) {
        return DL_ERR_BUSY;
    }
    if (dl->count >= DL_MAX_CHANNELS) {
        return DL_ERR_FULL;
    }

    dl_channel_t *c = &dl->ch[dl->count];

    /* strncpy() does not write a terminator when the source has sizeof c->name or more
     * characters, so copy one character less and terminate explicitly. */
    strncpy(c->name, name, sizeof c->name - 1);
    c->name[sizeof c->name - 1] = '\0';
    c->scale_micro = scale_micro;
    c->offset_milli = offset_milli;

    size_t i = 0;
    while (i < sizeof c->unit - 1 && unit[i] != '\0') {
        /* '[' ']' and ',' would break the header syntax */
        c->unit[i] = (unit[i] == '[' || unit[i] == ']' || unit[i] == ',') ? '_' : unit[i];
        i++;
    }
    c->unit[i] = '\0';
    c->decimals = decimals;

    dl->count++;
    return DL_OK;
}

int dl_find_channel(const datalog_t *dl, const char *name)
{
    if (dl == NULL || name == NULL) {
        return -1;
    }
    for (size_t i = 0; i < dl->count; i++) {
        if (strncmp(dl->ch[i].name, name, DL_NAME_MAX - 1) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* ---- CSV output ------------------------------------------------------------------------ */

int dl_format_header(const datalog_t *dl, char *out, size_t cap)
{
    sbuf_t sb;

    if (dl == NULL || out == NULL || cap == 0u) {
        return DL_ERR_ARG;
    }
    sb_init(&sb, out, cap);
    sb_puts(&sb, "t_ms");
    for (size_t i = 0; i < dl->count; i++) {
        const dl_channel_t *c = &dl->ch[i];
        sb_putc(&sb, ',');
        sb_puts(&sb, c->name);
        sb_putc(&sb, '[');
        sb_puts(&sb, c->unit);
        sb_putc(&sb, ']');
    }
    sb_putc(&sb, '\n');
    return sb.truncated ? DL_ERR_SIZE : (int)sb.len;
}

int dl_format_row(datalog_t *dl, uint32_t t_ms, const int32_t *raw, char *out, size_t cap)
{
    sbuf_t sb;

    if (dl == NULL || raw == NULL || out == NULL || cap == 0u) {
        return DL_ERR_ARG;
    }
    sb_init(&sb, out, cap);
    sb_put_u64(&sb, t_ms, 1);
    for (size_t i = 0; i < dl->count; i++) {
        const dl_channel_t *c = &dl->ch[i];
        int64_t milli = (int64_t)raw[i] * c->scale_micro / 1000 + c->offset_milli;
        sb_putc(&sb, ',');
        sb_put_milli(&sb, milli, c->decimals);
    }
    sb_putc(&sb, '\n');
    if (sb.truncated) {
        return DL_ERR_SIZE;
    }
    dl->rows_written++;
    return (int)sb.len;
}
