/*
 * bug_intra_object.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: the copy loop includes the terminator, so a 4-character tag writes 5 bytes into
 * tag[4]. The fifth byte lands in the neighbouring member `count`.
 *
 * This is an AddressSanitizer BLIND SPOT: the write stays inside the struct object, where
 * there is no red zone, so ASan alone reports nothing. UndefinedBehaviorSanitizer's
 * array-bounds check does catch it, because the compiler knows tag has 4 elements.
 * `make run-blindspot` runs it both ways.
 */
#include <stdio.h>
#include <string.h>

struct record {
    char tag[4];
    int  count;
};

static void set_tag(struct record *r, const char *tag)
{
    size_t n = strlen(tag);

    for (size_t i = 0; i <= n; i++) { /* BUG: copies the NUL into tag[4] */
        r->tag[i] = tag[i];
    }
}

int main(void)
{
    struct record rec = {"", 7};

    set_tag(&rec, "TEMP");
    printf("tag=%.4s count=%d (count was 7)\n", rec.tag, rec.count);
    return 0;
}
