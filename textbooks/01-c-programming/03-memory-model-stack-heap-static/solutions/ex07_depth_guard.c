/*
 * ex07_depth_guard.c - solution to exercise 7: recursion that refuses to outgrow a stack
 * budget instead of crashing.
 *
 * bracket_depth() checks that a string of '[' and ']' is balanced and returns its maximum
 * nesting depth. It is recursive (one call per nesting level), so hostile input controls
 * how much stack it uses. The guard measures the real distance, in bytes, between a local
 * of the outermost call and a local of the current call, and stops before the budget is
 * exceeded.
 *
 * - Addresses are compared as uintptr_t, never as pointers (different objects).
 * - Taking the absolute difference makes it independent of the growth direction.
 * - The guard needs headroom: the check runs BEFORE the next call, so the budget must
 *   leave room for one more frame plus whatever the leaf calls.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEPTH_ERR_UNBALANCED (-1L)
#define DEPTH_ERR_TOO_DEEP (-2L)

struct guard {
    uintptr_t anchor;  /* address of a local in the outermost call */
    size_t budget;     /* maximum distance from the anchor, in bytes */
    size_t worst_seen; /* largest distance actually reached (for reporting) */
};

static int guard_ok(struct guard *g, uintptr_t here)
{
    size_t used = (size_t)(here > g->anchor ? here - g->anchor : g->anchor - here);

    if (used > g->worst_seen) {
        g->worst_seen = used;
    }
    return used <= g->budget;
}

/* Parses a sequence of groups "[ ... ]" starting at *cursor. Returns the maximum depth of
 * that sequence, or a negative error. On return *cursor is at the first unconsumed char. */
static long parse_groups(const char **cursor, struct guard *g)
{
    volatile char marker = 0; /* its address stands for "where the stack is now" */
    long deepest = 0;

    if (!guard_ok(g, (uintptr_t)&marker)) {
        return DEPTH_ERR_TOO_DEEP;
    }
    while (**cursor == '[') {
        long inner;

        (*cursor)++;
        inner = parse_groups(cursor, g);
        if (inner < 0) {
            return inner;
        }
        if (**cursor != ']') {
            return DEPTH_ERR_UNBALANCED;
        }
        (*cursor)++;
        if (inner + 1 > deepest) {
            deepest = inner + 1;
        }
    }
    return deepest + (marker & 0);
}

static long bracket_depth(const char *text, size_t stack_budget, size_t *worst_seen)
{
    volatile char anchor = 0;
    struct guard g;
    const char *cursor = text;
    long depth;

    g.anchor = (uintptr_t)&anchor;
    g.budget = stack_budget;
    g.worst_seen = 0;
    depth = parse_groups(&cursor, &g);
    if (worst_seen != NULL) {
        *worst_seen = g.worst_seen;
    }
    if (depth >= 0 && *cursor != '\0') {
        return DEPTH_ERR_UNBALANCED; /* stray ']' or any other character */
    }
    return depth;
}

/* n opening brackets followed by n closing brackets. */
static char *nested(size_t n)
{
    char *s = malloc(2u * n + 1u);

    if (s != NULL) {
        memset(s, '[', n);
        memset(s + n, ']', n);
        s[2u * n] = '\0';
    }
    return s;
}

int main(void)
{
    const size_t budget = 64u * 1024u; /* far below any hosted default stack */
    size_t worst = 0;
    char *hostile = nested(1000000u);  /* would need tens of megabytes unguarded */
    char *modest = nested(100u);
    int failures = 0;
    long depth;

    if (hostile == NULL || modest == NULL) {
        free(hostile);
        free(modest);
        return 2;
    }
    failures += bracket_depth("", budget, NULL) != 0;
    failures += bracket_depth("[]", budget, NULL) != 1;
    failures += bracket_depth("[][[]][]", budget, NULL) != 2;
    failures += bracket_depth("[[]", budget, NULL) != DEPTH_ERR_UNBALANCED;
    failures += bracket_depth("[]]", budget, NULL) != DEPTH_ERR_UNBALANCED;
    failures += bracket_depth("[x]", budget, NULL) != DEPTH_ERR_UNBALANCED;

    depth = bracket_depth(modest, budget, &worst);
    printf("depth 100:       result %ld, stack reached %zu bytes\n", depth, worst);
    failures += depth != 100;

    depth = bracket_depth(hostile, budget, &worst);
    printf("depth 1,000,000: result %ld (too deep), stack reached %zu of %zu bytes\n", depth,
           worst, budget);
    failures += depth != DEPTH_ERR_TOO_DEEP;
    failures += worst > budget + 4096u; /* overshoot is at most one frame */

    free(hostile);
    free(modest);
    printf("%s\n", failures == 0 ? "ex07: PASS" : "ex07: FAIL");
    return failures == 0 ? 0 : 1;
}
