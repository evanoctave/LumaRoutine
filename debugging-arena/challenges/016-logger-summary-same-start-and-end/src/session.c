#include "session.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

void slog_init(session_log_t *log)
{
    memset(log, 0, sizeof *log);
}

static session_t *open_session(session_log_t *log, const char *name, size_t len)
{
    if (log->count >= SESSION_MAX || len == 0 || len >= SESSION_NAME_MAX) {
        return NULL;
    }
    session_t *s = &log->items[log->count++];
    memset(s, 0, sizeof *s);
    memcpy(s->name, name, len);
    s->name[len] = '\0';
    return s;
}

static session_t *current_session(session_log_t *log)
{
    if (log->count == 0) {
        return open_session(log, "(none)", 6);
    }
    return &log->items[log->count - 1];
}

/* Parse a decimal field that must end at `stop` (a comma or the end of the line). */
static int parse_field(const char **cursor, char stop, long long lo, long long hi, long long *out)
{
    char *end = NULL;

    errno = 0;
    long long v = strtoll(*cursor, &end, 10);
    if (end == *cursor || errno == ERANGE || *end != stop || v < lo || v > hi) {
        return -1;
    }
    *out = v;
    *cursor = (stop == '\0') ? end : end + 1;
    return 0;
}

static int feed_sample(session_log_t *log, const char *fields)
{
    long long epoch, temp;

    if (parse_field(&fields, ',', 0, UINT32_MAX, &epoch) != 0 ||
        parse_field(&fields, '\0', -27315, 200000, &temp) != 0) {
        return -1;
    }
    session_t *s = current_session(log);
    if (s == NULL) {
        return -1;
    }
    if (s->samples == 0) {
        s->first_s = (uint32_t)epoch;
        s->min_c100 = (int32_t)temp;
        s->max_c100 = (int32_t)temp;
    } else if ((uint32_t)epoch < s->last_s) {
        return -1;                       /* the logger never goes back in time; drop the record */
    }
    s->last_s = (uint32_t)epoch;
    if (temp < s->min_c100) { s->min_c100 = (int32_t)temp; }
    if (temp > s->max_c100) { s->max_c100 = (int32_t)temp; }
    s->sum_c100 += temp;
    s->samples++;
    return 0;
}

int slog_feed_line(session_log_t *log, const char *line)
{
    char buf[96];
    size_t len = strlen(line);

    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) {
        len--;
    }
    if (len == 0 || line[0] == '#') {
        return 0;
    }
    if (len >= sizeof buf || len < 3 || line[1] != ',') {
        log->bad_lines++;
        return -1;
    }
    memcpy(buf, line, len);
    buf[len] = '\0';

    int rc = -1;
    if (buf[0] == 'S') {
        rc = (open_session(log, buf + 2, len - 2) != NULL) ? 0 : -1;
    } else if (buf[0] == 'D') {
        rc = feed_sample(log, buf + 2);
    }
    if (rc != 0) {
        log->bad_lines++;
    }
    return rc;
}

unsigned slog_load(session_log_t *log, FILE *fp)
{
    char line[128];
    unsigned n = 0;

    while (fgets(line, sizeof line, fp) != NULL) {
        (void)slog_feed_line(log, line);
        n++;
    }
    return n;
}

int32_t session_mean_c100(const session_t *s)
{
    if (s->samples == 0) {
        return 0;
    }
    int64_t n = (int64_t)s->samples;
    int64_t half = n / 2;
    /* Round half away from zero; plain division would truncate toward zero. */
    return (int32_t)((s->sum_c100 >= 0) ? (s->sum_c100 + half) / n : (s->sum_c100 - half) / n);
}
