/* examples/from_cpp.c - the C spelling of things a C++ programmer reaches for.
 *
 * Every construct here is valid C11. Several are NOT valid C++ (implicit void* conversion,
 * out-of-order designated initializers, compound literals), which is the point.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* 1. Struct tags live in their own name space. "struct point" is the type's name; the typedef
 *    adds an ordinary identifier for it. C++ does this automatically; C does not. */
struct point {
    int32_t x;
    int32_t y;
};
typedef struct point point_t;

/* 2. A const-qualified object is NOT a constant expression in C, so it cannot size a
 *    file-scope array or label a case. Use an enumeration constant (or a macro). */
enum { MAX_POINTS = 4 };
static point_t table[MAX_POINTS];

/* 3. No overloading: one name, one function. Encode the type in the name... */
static int32_t max_i32(int32_t a, int32_t b) { return a > b ? a : b; }
static uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }
/*    ...and, if a single spelling is really wanted, dispatch at compile time with _Generic. */
#define MAX(a, b) _Generic((a), int32_t: max_i32, uint32_t: max_u32)((a), (b))

/* 4. No references: a function that must modify the caller's object takes its address.
 *    Returning a status and writing the result through a pointer is the usual C shape. */
static bool midpoint(const point_t *a, const point_t *b, point_t *out)
{
    if (a == NULL || b == NULL || out == NULL) {
        return false;
    }
    out->x = (a->x + b->x) / 2;
    out->y = (a->y + b->y) / 2;
    return true;
}

/* 5. "(void)" means "takes no arguments". In C11 an empty list "()" means "arguments not
 *    specified", which switches argument checking off. */
static size_t table_capacity(void)
{
    return sizeof table / sizeof table[0];
}

int main(void)
{
    /* Designated initializers: name the members; anything not named becomes zero. */
    point_t origin = {0};
    point_t p = {.y = 40, .x = 10}; /* any order is fine in C */
    point_t mid;
    if (midpoint(&origin, &p, &mid)) {
        printf("midpoint = (%d, %d)\n", (int)mid.x, (int)mid.y);
    }

    /* Compound literal: an unnamed object built in place. */
    table[0] = (point_t){.x = 1, .y = 2};
    printf("table[0] = (%d, %d), capacity %zu\n", (int)table[0].x, (int)table[0].y,
           table_capacity());

    printf("MAX(-3, 7) = %d, MAX(3u, 7u) = %u\n", (int)MAX((int32_t)-3, (int32_t)7),
           (unsigned)MAX((uint32_t)3, (uint32_t)7));

    /* malloc returns void *, which converts to any object pointer type without a cast in C.
     * There is no constructor: the memory is uninitialised until you write to it, and failure
     * is reported by a null pointer, not by an exception. */
    size_t count = 3;
    point_t *pts = malloc(count * sizeof *pts);
    if (pts == NULL) {
        fprintf(stderr, "out of memory\n");
        return EXIT_FAILURE;
    }
    for (size_t k = 0; k < count; k++) {
        pts[k] = (point_t){.x = (int32_t)k, .y = (int32_t)(k * k)};
    }
    printf("heap points: (%d,%d) (%d,%d) (%d,%d)\n", (int)pts[0].x, (int)pts[0].y, (int)pts[1].x,
           (int)pts[1].y, (int)pts[2].x, (int)pts[2].y);
    free(pts); /* no destructor runs: releasing every resource is your job, on every path */

    printf("sizeof('a') = %zu (a character constant is an int in C)\n", sizeof('a'));
    return EXIT_SUCCESS;
}
