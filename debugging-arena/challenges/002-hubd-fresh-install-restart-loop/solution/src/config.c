/* config.c - hubd configuration: defaults, parser, validation. */
#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "endpoint.h"

#define LINE_LEN 256

/* One bit per string field in config_t.owned: set when the string was allocated by us. */
enum {
    OWN_SITE         = 1u << 0,
    OWN_TOPIC_PREFIX = 1u << 1,
    OWN_UPSTREAM     = 1u << 2,
    OWN_SPOOL_DIR    = 1u << 3
};

static void set_error(char *err, size_t errlen, const char *fmt, ...)
{
    va_list ap;

    if (err == NULL || errlen == 0) {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(err, errlen, fmt, ap);
    va_end(ap);
}

static char *dup_string(const char *s)
{
    size_t n = strlen(s) + 1u;
    char  *p = malloc(n);

    if (p != NULL) {
        memcpy(p, s, n);
    }
    return p;
}

/* Replace one string field with a private copy of `value`. */
static int set_string(config_t *cfg, char **field, unsigned own_bit, const char *value)
{
    char *copy = dup_string(value);

    if (copy == NULL) {
        return -1;
    }
    if ((cfg->owned & own_bit) != 0u) {
        free(*field);
    }
    *field = copy;
    cfg->owned |= own_bit;
    return 0;
}

void config_init(config_t *cfg)
{
    memset(cfg, 0, sizeof *cfg);
    cfg->site          = "unnamed";
    cfg->topic_prefix  = "sensors";
    cfg->upstream      = "localhost:1883";
    cfg->spool_dir     = "/var/spool/hubd";
    cfg->interval_s    = 30;
    cfg->log_level     = LOG_INFO;
    cfg->upstream_host = NULL;
    cfg->upstream_port = 0;
    cfg->owned         = 0u;
}

void config_free(config_t *cfg)
{
    if ((cfg->owned & OWN_SITE) != 0u) {
        free(cfg->site);
    }
    if ((cfg->owned & OWN_TOPIC_PREFIX) != 0u) {
        free(cfg->topic_prefix);
    }
    if ((cfg->owned & OWN_UPSTREAM) != 0u) {
        free(cfg->upstream);
    }
    if ((cfg->owned & OWN_SPOOL_DIR) != 0u) {
        free(cfg->spool_dir);
    }
    memset(cfg, 0, sizeof *cfg);
}

/* Strip leading and trailing white space in place; returns the new start. */
static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return s;
}

static int parse_int(const char *text, int lo, int hi, int *out)
{
    char *end;
    long  v;

    errno = 0;
    v = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || v < lo || v > hi) {
        return -1;
    }
    *out = (int)v;
    return 0;
}

static int parse_log_level(const char *text, log_level_t *out)
{
    static const char *const names[] = { "error", "warn", "info", "debug" };
    size_t                   i;

    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(text, names[i]) == 0) {
            *out = (log_level_t)i;
            return 0;
        }
    }
    return -1;
}

static const char *log_level_name(log_level_t level)
{
    switch (level) {
    case LOG_ERROR: return "error";
    case LOG_WARN:  return "warn";
    case LOG_INFO:  return "info";
    case LOG_DEBUG: return "debug";
    }
    return "?";
}

/* Apply one `key = value` line. `line` is modified. */
static int apply_line(config_t *cfg, char *line, int lineno, char *err, size_t errlen)
{
    char *key = trim(line);
    char *eq;
    char *value;
    int   rc = 0;

    if (key[0] == '\0' || key[0] == '#') {
        return 0;
    }
    eq = strchr(key, '=');
    if (eq == NULL) {
        set_error(err, errlen, "line %d: expected 'key = value'", lineno);
        return -1;
    }
    *eq   = '\0';
    key   = trim(key);
    value = trim(eq + 1);
    if (value[0] == '\0') {
        set_error(err, errlen, "line %d: key '%s' has no value", lineno, key);
        return -1;
    }

    if (strcmp(key, "site") == 0) {
        rc = set_string(cfg, &cfg->site, OWN_SITE, value);
    } else if (strcmp(key, "topic_prefix") == 0) {
        rc = set_string(cfg, &cfg->topic_prefix, OWN_TOPIC_PREFIX, value);
    } else if (strcmp(key, "upstream") == 0) {
        rc = set_string(cfg, &cfg->upstream, OWN_UPSTREAM, value);
    } else if (strcmp(key, "spool_dir") == 0) {
        rc = set_string(cfg, &cfg->spool_dir, OWN_SPOOL_DIR, value);
    } else if (strcmp(key, "interval_s") == 0) {
        if (parse_int(value, 1, 3600, &cfg->interval_s) != 0) {
            set_error(err, errlen, "line %d: interval_s must be 1..3600", lineno);
            return -1;
        }
    } else if (strcmp(key, "log_level") == 0) {
        if (parse_log_level(value, &cfg->log_level) != 0) {
            set_error(err, errlen, "line %d: unknown log_level '%s'", lineno, value);
            return -1;
        }
    } else {
        set_error(err, errlen, "line %d: unknown key '%s'", lineno, key);
        return -1;
    }

    if (rc != 0) {
        set_error(err, errlen, "line %d: out of memory", lineno);
    }
    return rc;
}

static int valid_site_name(const char *s)
{
    if (*s == '\0') {
        return 0;
    }
    for (; *s != '\0'; s++) {
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_') {
            return 0;
        }
    }
    return 1;
}

/* Checks that need the complete configuration, and the derived fields. */
static int finalize(config_t *cfg, char *err, size_t errlen)
{
    if (!valid_site_name(cfg->site)) {
        set_error(err, errlen, "site '%s': only letters, digits, '-' and '_' are allowed", cfg->site);
        return -1;
    }
    if (cfg->topic_prefix[0] == '/' || strpbrk(cfg->topic_prefix, "#+ ") != NULL) {
        set_error(err, errlen, "topic_prefix '%s': must not start with '/' or contain '#', '+' or spaces",
                  cfg->topic_prefix);
        return -1;
    }
    if (cfg->spool_dir[0] != '/') {
        set_error(err, errlen, "spool_dir '%s': must be an absolute path", cfg->spool_dir);
        return -1;
    }
    /* endpoint_split() writes into the string it is given. The value from the file is a
     * private heap copy, but the built-in default is a string literal: copy it first. */
    if ((cfg->owned & OWN_UPSTREAM) == 0u &&
        set_string(cfg, &cfg->upstream, OWN_UPSTREAM, cfg->upstream) != 0) {
        set_error(err, errlen, "out of memory");
        return -1;
    }
    if (endpoint_split(cfg->upstream, &cfg->upstream_host, &cfg->upstream_port,
                       CONFIG_DEFAULT_PORT) != 0) {
        set_error(err, errlen, "upstream '%s': expected host or host:port with port 1..65535",
                  cfg->upstream);
        return -1;
    }
    return 0;
}

int config_load_stream(config_t *cfg, FILE *in, char *err, size_t errlen)
{
    char line[LINE_LEN];
    int  lineno = 0;

    config_init(cfg);
    while (fgets(line, sizeof line, in) != NULL) {
        lineno++;
        if (strchr(line, '\n') == NULL && !feof(in)) {
            set_error(err, errlen, "line %d: line too long", lineno);
            config_free(cfg);
            return -1;
        }
        if (apply_line(cfg, line, lineno, err, errlen) != 0) {
            config_free(cfg);
            return -1;
        }
    }
    if (ferror(in)) {
        set_error(err, errlen, "read error");
        config_free(cfg);
        return -1;
    }
    if (finalize(cfg, err, errlen) != 0) {
        config_free(cfg);
        return -1;
    }
    return 0;
}

int config_load_file(config_t *cfg, const char *path, char *err, size_t errlen)
{
    FILE *in = fopen(path, "r");
    int   rc;

    if (in == NULL) {
        set_error(err, errlen, "%s: %s", path, strerror(errno));
        memset(cfg, 0, sizeof *cfg);
        return -1;
    }
    rc = config_load_stream(cfg, in, err, errlen);
    fclose(in);
    return rc;
}

void config_print(const config_t *cfg, FILE *out)
{
    fprintf(out, "site         = %s\n", cfg->site);
    fprintf(out, "topic_prefix = %s\n", cfg->topic_prefix);
    fprintf(out, "upstream     = %s:%d\n", cfg->upstream_host, cfg->upstream_port);
    fprintf(out, "spool_dir    = %s\n", cfg->spool_dir);
    fprintf(out, "interval_s   = %d\n", cfg->interval_s);
    fprintf(out, "log_level    = %s\n", log_level_name(cfg->log_level));
}
