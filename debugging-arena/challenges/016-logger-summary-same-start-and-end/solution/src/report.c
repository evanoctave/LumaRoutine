#include "report.h"

#include <stdlib.h>

#include "timefmt.h"

/* Format 0.01 degC as "-12.34". `out` must hold at least 12 characters. */
static void fmt_temp(int32_t c100, char out[12])
{
    long whole = labs((long)c100) / 100;
    long frac = labs((long)c100) % 100;

    snprintf(out, 12, "%s%ld.%02ld", (c100 < 0) ? "-" : "", whole, frac);
}

int report_header(char *out, size_t cap)
{
    int n = snprintf(out, cap, "%-15s  %-8s  %-8s  %-9s  %7s  %8s  %8s  %8s",
                     "session", "start", "end", "span", "samples", "min", "max", "mean");
    return (n < 0 || (size_t)n >= cap) ? -1 : n;
}

int report_session_line(const session_t *s, char *out, size_t cap)
{
    char tmin[12], tmax[12], tmean[12];
    char start[TF_CLOCK_LEN], end[TF_CLOCK_LEN], span[TF_SPAN_LEN];

    if (s == NULL || s->samples == 0) {
        return -1;
    }
    fmt_temp(s->min_c100, tmin);
    fmt_temp(s->max_c100, tmax);
    fmt_temp(session_mean_c100(s), tmean);

    int n = snprintf(out, cap, "%-15s  %s  %s  %s  %7lu  %8s  %8s  %8s",
                     s->name, tf_clock(s->first_s, start), tf_clock(s->last_s, end),
                     tf_span(s->last_s - s->first_s, span),
                     (unsigned long)s->samples, tmin, tmax, tmean);
    return (n < 0 || (size_t)n >= cap) ? -1 : n;
}

unsigned report_write(const session_log_t *log, FILE *fp)
{
    char line[128];
    unsigned printed = 0;

    if (report_header(line, sizeof line) > 0) {
        fprintf(fp, "%s\n", line);
    }
    for (size_t i = 0; i < log->count; i++) {
        if (report_session_line(&log->items[i], line, sizeof line) > 0) {
            fprintf(fp, "%s\n", line);
            printed++;
        }
    }
    fprintf(fp, "%u session(s), %u line(s) skipped\n", printed, log->bad_lines);
    return printed;
}
