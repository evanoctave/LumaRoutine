#include "gateway.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "chan_registry.h"

/* One routing entry. The table is kept sorted by source id so that the per-sample lookup in
 * gw_ingest() is a binary search; the channel is resolved once, when the route is created,
 * so that the hot path does no string comparison at all.
 *
 * The route remembers the channel's *index*, not its address: the registry moves its records
 * when it grows, and an index stays valid across that move. */
typedef struct {
    uint16_t source_id;
    size_t   chan_index;
} route_t;

struct gateway {
    chan_registry_t reg;
    route_t        *routes;
    size_t          route_count;
    size_t          route_capacity;
    unsigned long   unrouted;
};

gateway_t *gw_create(void)
{
    gateway_t *gw = malloc(sizeof *gw);
    if (gw == NULL) {
        return NULL;
    }
    reg_init(&gw->reg);
    gw->routes = NULL;
    gw->route_count = 0;
    gw->route_capacity = 0;
    gw->unrouted = 0;
    return gw;
}

void gw_destroy(gateway_t *gw)
{
    if (gw == NULL) {
        return;
    }
    reg_free(&gw->reg);
    free(gw->routes);
    free(gw);
}

int gw_add_channel(gateway_t *gw, const char *name, const char *unit)
{
    if (name == NULL || unit == NULL || name[0] == '\0' ||
        strlen(name) >= CHAN_NAME_MAX || strlen(unit) >= CHAN_UNIT_MAX) {
        return GW_EINVAL;
    }
    if (reg_find(&gw->reg, name) != NULL) {
        return GW_EINVAL;
    }
    /* Name and unit are valid and unique, so the only remaining way to fail is memory. */
    return (reg_add(&gw->reg, name, unit) != NULL) ? GW_OK : GW_ENOMEM;
}

/* Index of the first route whose source id is >= `source_id` (== route_count if none). */
static size_t route_lower_bound(const gateway_t *gw, uint16_t source_id)
{
    size_t lo = 0;
    size_t hi = gw->route_count;

    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (gw->routes[mid].source_id < source_id) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

int gw_add_route(gateway_t *gw, uint16_t source_id, const char *channel_name)
{
    size_t chan_index = reg_index_of(&gw->reg, channel_name);
    if (chan_index == REG_NO_INDEX) {
        return GW_ENOCHAN;
    }
    size_t pos = route_lower_bound(gw, source_id);
    if (pos < gw->route_count && gw->routes[pos].source_id == source_id) {
        return GW_EINVAL;
    }
    if (gw->route_count == gw->route_capacity) {
        size_t cap = (gw->route_capacity == 0) ? 8 : gw->route_capacity * 2;
        route_t *routes = realloc(gw->routes, cap * sizeof *routes);
        if (routes == NULL) {
            return GW_ENOMEM;
        }
        gw->routes = routes;
        gw->route_capacity = cap;
    }
    /* Open a gap at `pos`; the regions overlap, hence memmove. */
    memmove(&gw->routes[pos + 1], &gw->routes[pos], (gw->route_count - pos) * sizeof gw->routes[0]);
    gw->routes[pos].source_id = source_id;
    gw->routes[pos].chan_index = chan_index;
    gw->route_count++;
    return GW_OK;
}

int gw_ingest(gateway_t *gw, uint16_t source_id, int32_t value_milli)
{
    size_t pos = route_lower_bound(gw, source_id);
    if (pos == gw->route_count || gw->routes[pos].source_id != source_id) {
        gw->unrouted++;
        return GW_ENOROUTE;
    }
    /* Resolve the index against the registry as it is *now*; the pointer is used immediately
     * and not kept. */
    channel_t *ch = reg_get(&gw->reg, gw->routes[pos].chan_index);
    if (ch == NULL) {
        gw->unrouted++;                   /* cannot happen while channels are never removed */
        return GW_ENOROUTE;
    }
    chan_record(ch, value_milli);
    return GW_OK;
}

/* Split `line` in place into at most `max` blank-separated words. Returns the word count;
 * more than `max` words is reported as max + 1. */
static size_t split_words(char *line, char **words, size_t max)
{
    size_t n = 0;
    char *p = line;

    for (;;) {
        while (*p != '\0' && isspace((unsigned char)*p)) { p++; }
        if (*p == '\0' || *p == '#') {
            break;
        }
        if (n == max) {
            return max + 1;
        }
        words[n++] = p;
        while (*p != '\0' && !isspace((unsigned char)*p)) { p++; }
        if (*p != '\0') {
            *p++ = '\0';
        }
    }
    return n;
}

static int parse_source_id(const char *text, uint16_t *out)
{
    char *end = NULL;

    errno = 0;
    unsigned long v = strtoul(text, &end, 0);
    if (end == text || *end != '\0' || errno == ERANGE || v > 0xFFFFul) {
        return -1;
    }
    *out = (uint16_t)v;
    return 0;
}

static int apply_statement(gateway_t *gw, char **words, size_t n)
{
    if (n == 3 && strcmp(words[0], "channel") == 0) {
        return gw_add_channel(gw, words[1], words[2]);
    }
    if (n == 3 && strcmp(words[0], "route") == 0) {
        uint16_t source_id;
        if (parse_source_id(words[1], &source_id) != 0) {
            return GW_EINVAL;
        }
        return gw_add_route(gw, source_id, words[2]);
    }
    return GW_EINVAL;
}

int gw_load_config(gateway_t *gw, FILE *fp, unsigned *bad_line)
{
    char line[160];
    char *words[3];
    unsigned lineno = 0;
    int first_error = GW_OK;

    if (bad_line != NULL) {
        *bad_line = 0;
    }
    while (fgets(line, sizeof line, fp) != NULL) {
        lineno++;
        size_t n = split_words(line, words, 3);
        if (n == 0) {
            continue;                     /* blank line or comment */
        }
        int rc = apply_statement(gw, words, n);
        if (rc != GW_OK && first_error == GW_OK) {
            first_error = rc;
            if (bad_line != NULL) {
                *bad_line = lineno;
            }
        }
    }
    return first_error;
}

size_t gw_channel_count(const gateway_t *gw)
{
    return reg_count(&gw->reg);
}

size_t gw_route_count(const gateway_t *gw)
{
    return gw->route_count;
}

unsigned long gw_unrouted(const gateway_t *gw)
{
    return gw->unrouted;
}

static void copy_stats(const channel_t *ch, gw_stats_t *out)
{
    out->samples = ch->samples;
    out->last = ch->last;
    out->min = ch->min;
    out->max = ch->max;
    out->sum = ch->sum;
}

int gw_channel_stats(const gateway_t *gw, const char *channel_name, gw_stats_t *out)
{
    for (size_t i = 0; i < reg_count(&gw->reg); i++) {
        const channel_t *ch = reg_at(&gw->reg, i);
        if (strcmp(ch->name, channel_name) == 0) {
            copy_stats(ch, out);
            return GW_OK;
        }
    }
    return GW_ENOCHAN;
}

/* Print 1/1000 fixed point with three decimals, right-aligned in 11 columns. */
static void print_milli(FILE *fp, int64_t v)
{
    char text[32];
    int64_t mag = (v < 0) ? -v : v;

    snprintf(text, sizeof text, "%s%lld.%03lld", (v < 0) ? "-" : "",
             (long long)(mag / 1000), (long long)(mag % 1000));
    fprintf(fp, " %11s", text);
}

void gw_print_stats(const gateway_t *gw, FILE *fp)
{
    fprintf(fp, "%-15s %-6s %8s %11s %11s %11s %11s\n",
            "channel", "unit", "samples", "last", "min", "max", "mean");
    for (size_t i = 0; i < reg_count(&gw->reg); i++) {
        const channel_t *ch = reg_at(&gw->reg, i);
        fprintf(fp, "%-15s %-6s %8lu", ch->name, ch->unit, (unsigned long)ch->samples);
        if (ch->samples == 0) {
            fprintf(fp, " %11s %11s %11s %11s\n", "-", "-", "-", "-");
            continue;
        }
        print_milli(fp, ch->last);
        print_milli(fp, ch->min);
        print_milli(fp, ch->max);
        print_milli(fp, ch->sum / (int64_t)ch->samples);
        fprintf(fp, "\n");
    }
    fprintf(fp, "%lu channel(s), %lu route(s), %lu sample(s) without a route\n",
            (unsigned long)reg_count(&gw->reg), (unsigned long)gw->route_count, gw->unrouted);
}
