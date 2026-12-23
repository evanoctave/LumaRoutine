/*
 * ex04_label.c - solution to exercise 4: three correct ways to return a string.
 *
 * The broken original returned the address of an automatic array. Each fix answers the
 * same question differently: WHO owns the bytes, and therefore how long do they live?
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LABEL_MAX 24

/* Fix A (preferred in firmware): the caller owns the storage. Reentrant, no hidden state,
 * no heap, and the caller chooses the lifetime (stack, static, struct member, ...).
 * Returns the number of characters needed (like snprintf), or -1 on a bad argument, so
 * truncation is detectable. */
static int label_format(char *out, size_t capacity, int id)
{
    if (out == NULL || capacity == 0) {
        return -1;
    }
    return snprintf(out, capacity, "sensor-%d", id);
}

/* Fix B: static storage. The pointer never dangles, but there is exactly one buffer:
 * every call overwrites the previous result, and the function is neither reentrant nor
 * thread-safe. Acceptable only when the result is consumed immediately. */
static const char *label_static(int id)
{
    static char label[LABEL_MAX];

    snprintf(label, sizeof label, "sensor-%d", id);
    return label;
}

/* Fix C: allocated storage. Each result is independent and lives until free(), but the
 * call can fail, the caller must remember to free, and firmware usually bans the heap. */
static char *label_alloc(int id)
{
    char *label = malloc(LABEL_MAX);

    if (label != NULL) {
        snprintf(label, LABEL_MAX, "sensor-%d", id);
    }
    return label;
}

int main(void)
{
    char a[LABEL_MAX];
    char b[LABEL_MAX];
    char tiny[4];
    const char *s1;
    const char *s2;
    char *h1 = label_alloc(5);
    char *h2 = label_alloc(6);
    int failures = 0;

    /* A: two results alive at once, each in storage the caller chose */
    failures += label_format(a, sizeof a, 1) != 8;
    failures += label_format(b, sizeof b, 2) != 8;
    failures += strcmp(a, "sensor-1") != 0 || strcmp(b, "sensor-2") != 0;
    failures += label_format(tiny, sizeof tiny, 3) < (int)sizeof tiny ? 1 : 0; /* truncated */
    failures += strcmp(tiny, "sen") != 0;
    failures += label_format(NULL, 8, 1) != -1;
    printf("A caller buffer : \"%s\" \"%s\" (truncated copy: \"%s\")\n", a, b, tiny);

    /* B: the second call silently replaces what s1 points at */
    s1 = label_static(3);
    s2 = label_static(4);
    failures += s1 != s2;
    printf("B static buffer : \"%s\" \"%s\"  <- same buffer, first result lost\n", s1, s2);

    /* C: independent results, explicit lifetime */
    if (h1 == NULL || h2 == NULL) {
        free(h1);
        free(h2);
        return 2;
    }
    failures += strcmp(h1, "sensor-5") != 0 || strcmp(h2, "sensor-6") != 0;
    printf("C heap          : \"%s\" \"%s\"\n", h1, h2);
    free(h1);
    free(h2);

    printf("%s\n", failures == 0 ? "ex04: PASS" : "ex04: FAIL");
    return failures == 0 ? 0 : 1;
}
