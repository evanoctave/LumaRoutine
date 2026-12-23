/* Unit tests for the dlreport summary. Do not edit: `make test` must pass with this file as is.
 *
 * Only the functions declared in session.h and report.h are used here, so the internals
 * (including timefmt.h) may be reshaped freely.
 */
#include <stdio.h>
#include <string.h>

#include "report.h"
#include "session.h"

static int g_checks;
static int g_failed;

#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        g_checks++;                                                            \
        if (!(cond)) {                                                         \
            g_failed++;                                                        \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                      \
            printf(__VA_ARGS__);                                               \
            printf("\n");                                                      \
        }                                                                      \
    } while (0)

/* Copy column `index` (0-based, columns are separated by runs of spaces) of `line` into `out`. */
static void column(const char *line, int index, char *out, size_t cap)
{
    const char *p = line;
    out[0] = '\0';
    for (int col = 0; ; col++) {
        while (*p == ' ') { p++; }
        if (*p == '\0') { return; }
        const char *start = p;
        while (*p != ' ' && *p != '\0') { p++; }
        if (col == index) {
            size_t len = (size_t)(p - start);
            if (len >= cap) { len = cap - 1; }
            memcpy(out, start, len);
            out[len] = '\0';
            return;
        }
    }
}

static void feed(session_log_t *log, const char *const *lines, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        (void)slog_feed_line(log, lines[i]);
    }
}

static void expect_column(const char *line, int index, const char *what, const char *want)
{
    char got[32];
    column(line, index, got, sizeof got);
    CHECK(strcmp(got, want) == 0, "%s column: expected \"%s\", got \"%s\"\n         line: %s",
          what, want, got, line);
}

static void test_parsing_and_stats(void)
{
    static const char *const lines[] = {
        "# unit 07",
        "S,soak-60",
        "D,1775981702,2481",       /* 08:15:02 */
        "D,1775982000,6107\n",
        "D,1775983660,5990\r\n",   /* 08:47:40 */
        "D,1775983000,5000",       /* goes back in time: skipped */
        "X,what",
        "D,12,",
    };
    session_log_t log;
    slog_init(&log);
    feed(&log, lines, sizeof lines / sizeof lines[0]);

    CHECK(log.count == 1, "expected 1 session, got %lu", (unsigned long)log.count);
    CHECK(log.bad_lines == 3, "expected 3 skipped lines, got %u", log.bad_lines);
    const session_t *s = &log.items[0];
    CHECK(s->samples == 3, "samples = %lu", (unsigned long)s->samples);
    CHECK(s->first_s == 1775981702u && s->last_s == 1775983660u, "first/last = %lu/%lu",
          (unsigned long)s->first_s, (unsigned long)s->last_s);
    CHECK(s->min_c100 == 2481 && s->max_c100 == 6107, "min/max = %ld/%ld",
          (long)s->min_c100, (long)s->max_c100);
    CHECK(session_mean_c100(s) == 4859, "mean = %ld", (long)session_mean_c100(s));
}

static void test_single_line(void)
{
    static const char *const lines[] = {
        "S,soak-60", "D,1775981702,2481", "D,1775982000,6107", "D,1775983660,5990",
    };
    session_log_t log;
    char line[160];

    slog_init(&log);
    feed(&log, lines, sizeof lines / sizeof lines[0]);
    int n = report_session_line(&log.items[0], line, sizeof line);
    CHECK(n > 0 && (size_t)n == strlen(line), "report_session_line returned %d", n);

    expect_column(line, 0, "name", "soak-60");
    expect_column(line, 1, "start", "08:15:02");
    expect_column(line, 2, "end", "08:47:40");
    expect_column(line, 3, "span", "000:32:38");
    expect_column(line, 4, "samples", "3");
    expect_column(line, 5, "min", "24.81");
    expect_column(line, 6, "max", "61.07");
    expect_column(line, 7, "mean", "48.59");
    CHECK(strcmp(line, "soak-60          08:15:02  08:47:40  000:32:38        3"
                       "     24.81     61.07     48.59") == 0,
          "layout differs from the documented format:\n         \"%s\"", line);
}

static void test_midnight_and_negative(void)
{
    static const char *const lines[] = {
        "S,overnight", "D,1776015900,-150", "D,1776040000,-1234", "D,1776067060,-5",
    };
    session_log_t log;
    char line[160];

    slog_init(&log);
    feed(&log, lines, sizeof lines / sizeof lines[0]);
    CHECK(report_session_line(&log.items[0], line, sizeof line) > 0, "no line produced");
    expect_column(line, 1, "start", "17:45:00");
    expect_column(line, 2, "end", "07:57:40");       /* next day: only the time of day is shown */
    expect_column(line, 3, "span", "014:12:40");
    expect_column(line, 5, "min", "-12.34");
    expect_column(line, 6, "max", "-0.05");
    expect_column(line, 7, "mean", "-4.63");
}

static void test_one_sample_session(void)
{
    static const char *const lines[] = { "S,blip", "D,1775952000,2000" };
    session_log_t log;
    char line[160];

    slog_init(&log);
    feed(&log, lines, 2);
    CHECK(report_session_line(&log.items[0], line, sizeof line) > 0, "no line produced");
    expect_column(line, 1, "start", "00:00:00");
    expect_column(line, 2, "end", "00:00:00");
    expect_column(line, 3, "span", "000:00:00");
}

static void test_limits(void)
{
    session_t empty;
    char line[160];
    char tiny[20];

    memset(&empty, 0, sizeof empty);
    CHECK(report_session_line(&empty, line, sizeof line) == -1, "empty session must be rejected");

    static const char *const lines[] = { "S,a", "D,100,0", "D,200,100" };
    session_log_t log;
    slog_init(&log);
    feed(&log, lines, 3);
    CHECK(report_session_line(&log.items[0], tiny, sizeof tiny) == -1, "short buffer must be rejected");
    CHECK(report_header(line, sizeof line) > 0, "header");
    CHECK(strstr(line, "start") != NULL && strstr(line, "end") != NULL, "header columns");
}

static void test_whole_report(void)
{
    static const char *const lines[] = {
        "D,1775980800,2100",               /* before any S record -> "(none)" */
        "S,first", "D,1775984461,2000", "D,1775988122,3000",       /* 09:01:01 .. 10:02:02 */
        "S,empty",
        "S,second", "D,1775991783,1000", "D,1775995444,-1000",     /* 11:03:03 .. 12:04:04 */
    };
    session_log_t log;
    char text[1024];
    char row[160];

    slog_init(&log);
    feed(&log, lines, sizeof lines / sizeof lines[0]);

    FILE *fp = tmpfile();
    CHECK(fp != NULL, "tmpfile failed");
    if (fp == NULL) { return; }
    unsigned printed = report_write(&log, fp);
    CHECK(printed == 3, "expected 3 session lines, got %u", printed);
    rewind(fp);
    size_t got = fread(text, 1, sizeof text - 1, fp);
    text[got] = '\0';
    fclose(fp);

    /* line 0 = header, 1 = (none), 2 = first, 3 = second, 4 = footer */
    const char *p = text;
    int lineno = 0;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);
        if (len >= sizeof row) { len = sizeof row - 1; }
        memcpy(row, p, len);
        row[len] = '\0';
        if (lineno == 1) {
            expect_column(row, 1, "(none) start", "08:00:00");
            expect_column(row, 2, "(none) end", "08:00:00");
        } else if (lineno == 2) {
            expect_column(row, 0, "name", "first");
            expect_column(row, 1, "first start", "09:01:01");
            expect_column(row, 2, "first end", "10:02:02");
            expect_column(row, 3, "first span", "001:01:01");
        } else if (lineno == 3) {
            expect_column(row, 0, "name", "second");
            expect_column(row, 1, "second start", "11:03:03");
            expect_column(row, 2, "second end", "12:04:04");
            expect_column(row, 7, "second mean", "0.00");
        } else if (lineno == 4) {
            CHECK(strcmp(row, "3 session(s), 0 line(s) skipped") == 0, "footer: \"%s\"", row);
        }
        lineno++;
        p += len + ((eol != NULL) ? 1 : 0);
    }
    CHECK(lineno == 5, "expected 5 output lines, got %d", lineno);
}

int main(void)
{
    static const struct { const char *name; void (*fn)(void); } tests[] = {
        { "parsing_and_stats", test_parsing_and_stats },
        { "single_line", test_single_line },
        { "midnight_and_negative", test_midnight_and_negative },
        { "one_sample_session", test_one_sample_session },
        { "limits", test_limits },
        { "whole_report", test_whole_report },
    };

    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int before = g_failed;
        tests[i].fn();
        printf("%-4s %s\n", (g_failed == before) ? "ok" : "FAIL", tests[i].name);
    }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
