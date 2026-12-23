/* Schedule plan loader. Format: docs/plan-format.md, API: include/plan.h. */
#include "plan.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define MAX_PERIOD_S (7u * 24u * 3600u)

typedef struct {
    plan_t        *plan;
    plan_source_fn source;
    void          *ctx;
    /* Names of the plans currently being loaded, root first; used to detect cycles. */
    const char    *chain[PLAN_MAX_INCLUDE_DEPTH + 1];
    /* Resolved name of the plan at each level below the root. */
    char           names[PLAN_MAX_INCLUDE_DEPTH + 1][PLAN_NAME_MAX];
    /* Work space for building a name. It is finished with before the loader descends, so
     * one copy serves every level; inside the recursion it would be paid once per level. */
    char           joined[PLAN_PATH_MAX];
    char           resolved[PLAN_PATH_MAX];
} loader_t;

static plan_status_t fail(loader_t *ld, plan_status_t st, const char *name, uint32_t lineno,
                          const char *what)
{
    snprintf(ld->plan->error, sizeof ld->plan->error, "%s:%lu: %s", name, (unsigned long)lineno,
             what);
    return st;
}

/* ------------------------------------------------------------------ lexing */

static bool is_blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

/* Copy the next line of *cursor (without its newline) into out. Returns false at the end of
 * the text. *too_long is set when the line did not fit; the rest of it is skipped. */
static bool read_line(const char **cursor, char *out, size_t cap, bool *too_long)
{
    const char *p = *cursor;
    size_t n = 0;
    *too_long = false;
    if (*p == '\0') {
        return false;
    }
    while (*p != '\0' && *p != '\n') {
        if (n + 1 < cap) {
            out[n++] = *p;
        } else {
            *too_long = true;
        }
        p++;
    }
    out[n] = '\0';
    *cursor = (*p == '\n') ? p + 1 : p;
    return true;
}

/* Cut the next blank-separated word out of *p (NUL-terminating it in place) and advance *p
 * past it. Returns NULL when only blanks are left. */
static char *take_word(char **p)
{
    char *s = *p;
    while (is_blank(*s)) {
        s++;
    }
    if (*s == '\0') {
        *p = s;
        return NULL;
    }
    char *end = s;
    while (*end != '\0' && !is_blank(*end)) {
        end++;
    }
    if (*end != '\0') {
        *end++ = '\0';
    }
    *p = end;
    return s;
}

/* Trim blanks at both ends, in place. */
static char *trim(char *s)
{
    while (is_blank(*s)) {
        s++;
    }
    size_t n = strlen(s);
    while (n > 0 && is_blank(s[n - 1])) {
        s[--n] = '\0';
    }
    return s;
}

/* "90s", "15m", "6h" -> seconds. Returns false for anything else or more than 7 days. */
static bool parse_period(const char *s, uint32_t *out)
{
    uint32_t v = 0;
    size_t digits = 0;
    while (*s >= '0' && *s <= '9') {
        if (v > MAX_PERIOD_S) {
            return false;
        }
        v = v * 10u + (uint32_t)(*s - '0');
        s++;
        digits++;
    }
    if (digits == 0 || s[0] == '\0' || s[1] != '\0') {
        return false;
    }
    uint32_t unit = (s[0] == 's') ? 1u : (s[0] == 'm') ? 60u : (s[0] == 'h') ? 3600u : 0u;
    if (unit == 0 || v == 0 || v > MAX_PERIOD_S / unit) {
        return false;
    }
    *out = v * unit;
    return true;
}

static bool valid_job_name(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n >= PLAN_JOB_NAME_MAX) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '-' || c == '_' || c == '.';
        if (!ok) {
            return false;
        }
    }
    return true;
}

/* -------------------------------------------------------------------- jobs */

/* rest = everything after the word "job": NAME every PERIOD run COMMAND */
static plan_status_t parse_job(loader_t *ld, const char *source, uint32_t lineno, char *rest)
{
    plan_t *plan = ld->plan;
    char *name = take_word(&rest);
    char *kw_every = take_word(&rest);
    char *period = take_word(&rest);
    char *kw_run = take_word(&rest);
    char *command = trim(rest);
    uint32_t period_s = 0;

    if (name == NULL || kw_every == NULL || period == NULL || kw_run == NULL ||
        strcmp(kw_every, "every") != 0 || strcmp(kw_run, "run") != 0) {
        return fail(ld, PLAN_ERR_SYNTAX, source, lineno, "expected: job NAME every PERIOD run COMMAND");
    }
    if (!valid_job_name(name)) {
        return fail(ld, PLAN_ERR_SYNTAX, source, lineno, "bad job name");
    }
    if (!parse_period(period, &period_s)) {
        return fail(ld, PLAN_ERR_SYNTAX, source, lineno, "bad period");
    }
    if (command[0] == '\0' || strlen(command) >= PLAN_COMMAND_MAX) {
        return fail(ld, PLAN_ERR_SYNTAX, source, lineno, "command missing or too long");
    }
    for (size_t i = 0; i < plan->count; i++) {
        if (strcmp(plan->jobs[i].name, name) == 0) {
            return fail(ld, PLAN_ERR_DUPLICATE, source, lineno, "job defined twice");
        }
    }
    if (plan->count == PLAN_MAX_JOBS) {
        return fail(ld, PLAN_ERR_TOO_MANY, source, lineno, "too many jobs");
    }

    plan_job_t *job = &plan->jobs[plan->count++];
    memset(job, 0, sizeof *job);
    memcpy(job->name, name, strlen(name));
    memcpy(job->command, command, strlen(command));
    memcpy(job->source, source, strlen(source));      /* plan names are < PLAN_NAME_MAX */
    job->period_s = period_s;
    job->line = lineno;
    return PLAN_OK;
}

/* ---------------------------------------------------------------- includes */

/* Join the directory part of `from` with `arg` into joined[] ("a/b.plan" + "c.plan" ->
 * "a/c.plan"). A leading '/' in arg means: relative to the plan root. */
static void join_names(const char *from, const char *arg, char *joined, size_t cap)
{
    const char *slash = strrchr(from, '/');
    size_t dir_len = (arg[0] == '/' || slash == NULL) ? 0 : (size_t)(slash - from) + 1;
    snprintf(joined, cap, "%.*s%s", (int)dir_len, from, arg);
}

/* Resolve "." and ".." segments and repeated slashes of `joined` into out[].
 * Returns false when the name climbs above the plan root or does not fit. */
static bool normalise(const char *joined, char *out, size_t cap)
{
    size_t len = 0;
    const char *seg = joined;
    out[0] = '\0';
    while (*seg != '\0') {
        const char *end = strchr(seg, '/');
        size_t n = (end != NULL) ? (size_t)(end - seg) : strlen(seg);
        if (n == 2 && seg[0] == '.' && seg[1] == '.') {
            if (len == 0) {
                return false;                         /* above the root */
            }
            while (len > 0 && out[len - 1] != '/') {
                len--;
            }
            if (len > 0) {
                len--;                                /* drop the slash too */
            }
            out[len] = '\0';
        } else if (n > 0 && !(n == 1 && seg[0] == '.')) {
            size_t need = n + ((len > 0) ? 1u : 0u);
            if (len + need + 1 > cap) {
                return false;
            }
            if (len > 0) {
                out[len++] = '/';
            }
            memcpy(out + len, seg, n);
            len += n;
            out[len] = '\0';
        }
        seg += n;
        if (*seg == '/') {
            seg++;
        }
    }
    return true;
}

static plan_status_t load_file(loader_t *ld, const char *name, int depth, const char *from,
                               uint32_t from_line);

/* arg = everything after the word "include" on line `lineno` of plan `from` (at `depth`). */
static plan_status_t handle_include(loader_t *ld, const char *from, uint32_t lineno, char *arg,
                                    int depth)
{
    arg = trim(arg);
    if (arg[0] == '\0') {
        return fail(ld, PLAN_ERR_SYNTAX, from, lineno, "include needs a plan name");
    }
    if (depth >= PLAN_MAX_INCLUDE_DEPTH) {
        return fail(ld, PLAN_ERR_DEPTH, from, lineno, "includes nested too deeply");
    }
    join_names(from, arg, ld->joined, sizeof ld->joined);
    if (!normalise(ld->joined, ld->resolved, sizeof ld->resolved) || ld->resolved[0] == '\0' ||
        strlen(ld->resolved) >= PLAN_NAME_MAX) {
        return fail(ld, PLAN_ERR_NAME, from, lineno, "bad include name");
    }
    for (int i = 0; i <= depth; i++) {
        if (strcmp(ld->chain[i], ld->resolved) == 0) {
            return fail(ld, PLAN_ERR_CYCLE, from, lineno, "plan includes itself");
        }
    }
    char *name = ld->names[depth + 1];
    memcpy(name, ld->resolved, strlen(ld->resolved) + 1);
    return load_file(ld, name, depth + 1, from, lineno);
}

/* Load one plan. `from`/`from_line` say where it was requested, for error messages. */
static plan_status_t load_file(loader_t *ld, const char *name, int depth, const char *from,
                               uint32_t from_line)
{
    char        line[PLAN_LINE_MAX];
    uint32_t    lineno = 0;
    bool        too_long = false;
    const char *text = ld->source(ld->ctx, name);

    if (text == NULL) {
        return fail(ld, PLAN_ERR_NOT_FOUND, from, from_line, "plan not found");
    }
    ld->chain[depth] = name;

    while (read_line(&text, line, sizeof line, &too_long)) {
        plan_status_t st = PLAN_OK;
        char *rest = line;
        lineno++;
        if (too_long) {
            return fail(ld, PLAN_ERR_SYNTAX, name, lineno, "line too long");
        }
        char *word = take_word(&rest);
        if (word == NULL || word[0] == '#') {
            continue;
        }
        if (strcmp(word, "job") == 0) {
            st = parse_job(ld, name, lineno, rest);
        } else if (strcmp(word, "include") == 0) {
            st = handle_include(ld, name, lineno, rest, depth);
        } else {
            st = fail(ld, PLAN_ERR_SYNTAX, name, lineno, "unknown directive");
        }
        if (st != PLAN_OK) {
            return st;
        }
    }
    return PLAN_OK;
}

plan_status_t plan_load(plan_t *plan, const char *root_name, plan_source_fn source, void *ctx)
{
    loader_t ld;
    memset(&ld, 0, sizeof ld);
    ld.plan = plan;
    ld.source = source;
    ld.ctx = ctx;
    plan->count = 0;
    plan->error[0] = '\0';

    if (root_name == NULL || root_name[0] == '\0' || strlen(root_name) >= PLAN_NAME_MAX) {
        snprintf(plan->error, sizeof plan->error, "bad root plan name");
        return PLAN_ERR_NAME;
    }
    plan_status_t st = load_file(&ld, root_name, 0, root_name, 0);
    if (st != PLAN_OK) {
        plan->count = 0;
    }
    return st;
}

const char *plan_status_str(plan_status_t st)
{
    switch (st) {
    case PLAN_OK:            return "ok";
    case PLAN_ERR_NOT_FOUND: return "plan not found";
    case PLAN_ERR_SYNTAX:    return "syntax error";
    case PLAN_ERR_NAME:      return "bad plan name";
    case PLAN_ERR_DEPTH:     return "includes nested too deeply";
    case PLAN_ERR_CYCLE:     return "include cycle";
    case PLAN_ERR_DUPLICATE: return "duplicate job";
    case PLAN_ERR_TOO_MANY:  return "too many jobs";
    default:                 return "unknown status";
    }
}
