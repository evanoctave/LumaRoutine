/* solutions/ex11_port.c - exercise 11: the C++ program of exercises.md ported to C11. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* C++: struct Reading { ...; bool valid = false; };  C has no default member initializers;
 * zero-initialise objects at the point of creation instead ({0} or calloc). */
struct reading {
    uint32_t id;
    double celsius;
    bool valid;
};

/* C++ overloads scale(Reading&, double) and scale(Reading&, int). C has one function per
 * name, and no references: two names, and the object is passed by address. */
static void reading_scale_factor(struct reading *r, double factor)
{
    r->celsius *= factor;
}

static void reading_scale_percent(struct reading *r, int percent)
{
    r->celsius = r->celsius * percent / 100;
}

int main(void)
{
    enum { COUNT = 3 };

    /* C++: new Reading[3]{}  ->  calloc: zeroed memory, no constructors, NULL on failure. */
    struct reading *r = calloc(COUNT, sizeof *r);
    if (r == NULL) {
        fprintf(stderr, "out of memory\n");
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < COUNT; i++) {
        r[i].id = (uint32_t)i;
        r[i].celsius = 20.0 + (double)i;
        r[i].valid = true;
    }
    reading_scale_factor(&r[0], 1.5);
    reading_scale_percent(&r[1], 50);

    /* std::cout prints doubles like %g: shortest form with up to 6 significant digits. */
    printf("%g %g\n", r[0].celsius, r[1].celsius);

    free(r); /* C++: delete[] r; */
    return EXIT_SUCCESS;
}
