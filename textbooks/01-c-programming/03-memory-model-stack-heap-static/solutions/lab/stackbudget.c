/*
 * stackbudget.c - reference solution for the tb-1-03 lab.
 *
 * sb_worst_case() is deliberately NOT recursive. The obvious solution is a depth-first
 * search that calls itself once per call-graph level; this one resolves functions bottom-up
 * in repeated passes instead, so its own stack need is one fixed frame whatever the graph
 * looks like. See NOTES.md for the comparison and the measured numbers.
 */
#include <string.h>

#include "stackbudget.h"

/* Index of `name` in the table, or -1. */
static int find(const sb_graph_t *g, const char *name)
{
    size_t i;

    for (i = 0; i < g->func_count; i++) {
        if (strcmp(g->funcs[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static uint32_t saturating_add(uint32_t a, uint32_t b)
{
    return (b > UINT32_MAX - a) ? UINT32_MAX : a + b;
}

void sb_init(sb_graph_t *g)
{
    if (g != NULL) {
        g->func_count = 0;
        g->edge_count = 0;
    }
}

sb_status_t sb_add_function(sb_graph_t *g, const char *name, uint32_t frame_bytes,
                            sb_kind_t kind)
{
    size_t length;
    sb_func_t *f;

    if (g == NULL || name == NULL) {
        return SB_ERR_ARG;
    }
    length = strlen(name);
    if (length == 0 || length >= SB_NAME_MAX) {
        return SB_ERR_ARG;
    }
    if (find(g, name) >= 0) {
        return SB_ERR_DUPLICATE;
    }
    if (g->func_count >= SB_MAX_FUNCS) {
        return SB_ERR_FULL;
    }
    f = &g->funcs[g->func_count++];
    memcpy(f->name, name, length + 1u);
    f->frame_bytes = frame_bytes;
    f->kind = kind;
    return SB_OK;
}

sb_status_t sb_add_call(sb_graph_t *g, const char *caller, const char *callee)
{
    int from;
    int to;
    size_t i;

    if (g == NULL || caller == NULL || callee == NULL) {
        return SB_ERR_ARG;
    }
    from = find(g, caller);
    to = find(g, callee);
    if (from < 0 || to < 0) {
        return SB_ERR_UNKNOWN;
    }
    for (i = 0; i < g->edge_count; i++) {
        if (g->edges[i].caller == (uint8_t)from && g->edges[i].callee == (uint8_t)to) {
            return SB_OK; /* already recorded */
        }
    }
    if (g->edge_count >= SB_MAX_EDGES) {
        return SB_ERR_FULL;
    }
    g->edges[g->edge_count].caller = (uint8_t)from;
    g->edges[g->edge_count].callee = (uint8_t)to;
    g->edge_count++;
    return SB_OK;
}

sb_status_t sb_parse_su_line(const char *line, char *name, size_t name_cap, uint32_t *bytes,
                             sb_kind_t *kind)
{
    const char *tab1;
    const char *tab2;
    const char *name_start = NULL;
    const char *p;
    const char *qualifier;
    size_t name_length;
    size_t qualifier_length;
    uint32_t value = 0;

    if (line == NULL || name == NULL || bytes == NULL || kind == NULL) {
        return SB_ERR_ARG;
    }

    /* field 1: location and name, up to the first TAB */
    tab1 = strchr(line, '\t');
    if (tab1 == NULL) {
        return SB_ERR_PARSE;
    }
    for (p = line; p < tab1; p++) {
        if (*p == ':') {
            name_start = p + 1; /* remember the position after the LAST ':' */
        }
    }
    if (name_start == NULL || name_start == tab1) {
        return SB_ERR_PARSE;
    }
    name_length = (size_t)(tab1 - name_start);

    /* field 2: decimal digits only, checked for overflow before each step */
    tab2 = strchr(tab1 + 1, '\t');
    if (tab2 == NULL || tab2 == tab1 + 1) {
        return SB_ERR_PARSE;
    }
    for (p = tab1 + 1; p < tab2; p++) {
        uint32_t digit;

        if (*p < '0' || *p > '9') {
            return SB_ERR_PARSE;
        }
        digit = (uint32_t)(*p - '0');
        if (value > (UINT32_MAX - digit) / 10u) {
            return SB_ERR_PARSE;
        }
        value = value * 10u + digit;
    }

    /* field 3: qualifier, with at most one line ending after it */
    qualifier = tab2 + 1;
    qualifier_length = strlen(qualifier);
    if (qualifier_length > 0 && qualifier[qualifier_length - 1u] == '\n') {
        qualifier_length--;
        if (qualifier_length > 0 && qualifier[qualifier_length - 1u] == '\r') {
            qualifier_length--;
        }
    }
    if (qualifier_length == 6 && memcmp(qualifier, "static", 6) == 0) {
        *kind = SB_STATIC;
    } else if (qualifier_length == 7 && memcmp(qualifier, "dynamic", 7) == 0) {
        *kind = SB_DYNAMIC;
    } else if (qualifier_length == 15 && memcmp(qualifier, "dynamic,bounded", 15) == 0) {
        *kind = SB_DYNAMIC_BOUNDED;
    } else {
        return SB_ERR_PARSE;
    }

    /* The line is well formed; only now is a too-small name buffer the caller's error. */
    if (name_length >= name_cap) {
        return SB_ERR_ARG;
    }
    memcpy(name, name_start, name_length);
    name[name_length] = '\0';
    *bytes = value;
    return SB_OK;
}

sb_status_t sb_worst_case(const sb_graph_t *g, const char *entry, uint32_t *bytes_out)
{
    uint8_t reachable[SB_MAX_FUNCS] = {0};
    uint8_t resolved[SB_MAX_FUNCS] = {0};
    uint32_t worst[SB_MAX_FUNCS] = {0};
    int start;
    int progress;
    size_t i;
    size_t e;

    if (g == NULL || entry == NULL || bytes_out == NULL) {
        return SB_ERR_ARG;
    }
    start = find(g, entry);
    if (start < 0) {
        return SB_ERR_UNKNOWN;
    }

    /* Pass 1: mark everything reachable from the entry (fixed point over the edge list). */
    reachable[start] = 1;
    do {
        progress = 0;
        for (e = 0; e < g->edge_count; e++) {
            if (reachable[g->edges[e].caller] && !reachable[g->edges[e].callee]) {
                reachable[g->edges[e].callee] = 1;
                progress = 1;
            }
        }
    } while (progress);

    for (i = 0; i < g->func_count; i++) {
        if (reachable[i] && g->funcs[i].kind == SB_DYNAMIC) {
            return SB_ERR_UNBOUNDED;
        }
    }

    /* Pass 2: a function can be resolved once all of its callees are resolved. Leaves go
     * first; every pass resolves at least one more function unless only cycles are left.
     * A function on a cycle (or calling into one) therefore never gets resolved. */
    do {
        progress = 0;
        for (i = 0; i < g->func_count; i++) {
            uint32_t deepest_callee = 0;
            int ready = 1;

            if (!reachable[i] || resolved[i]) {
                continue;
            }
            for (e = 0; e < g->edge_count; e++) {
                if (g->edges[e].caller != i) {
                    continue;
                }
                if (!resolved[g->edges[e].callee]) {
                    ready = 0;
                    break;
                }
                if (worst[g->edges[e].callee] > deepest_callee) {
                    deepest_callee = worst[g->edges[e].callee];
                }
            }
            if (ready) {
                worst[i] = saturating_add(g->funcs[i].frame_bytes, deepest_callee);
                resolved[i] = 1;
                progress = 1;
            }
        }
    } while (progress);

    if (!resolved[start]) {
        return SB_ERR_RECURSION;
    }
    *bytes_out = worst[start];
    return SB_OK;
}
