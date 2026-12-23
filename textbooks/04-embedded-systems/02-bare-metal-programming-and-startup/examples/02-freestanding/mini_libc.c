/* mini_libc.c - the four functions GCC expects every environment to provide, hosted or not:
 * memcpy, memmove, memset and memcmp (GCC manual, "Language Standards Supported by GCC").
 *
 * Byte-at-a-time versions: correct and small, not fast. A real project uses the tuned versions
 * from newlib or from the silicon vendor.
 *
 * TRAP: compiled at -O2 WITHOUT -ffreestanding (or -fno-builtin), GCC recognises the loop in
 * memset() as "this is a memset" and replaces it with a call to memset - infinite recursion.
 * `make demo-loop-idiom` shows the transformation. The Makefile compiles this file with
 * -ffreestanding and, to make the intent explicit and independent of other flags, with
 * -fno-tree-loop-distribute-patterns, the option that disables the transformation.
 */
#include <stddef.h>

void *memcpy(void *restrict dst, const void *restrict src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n-- != 0u) {
        *d++ = *s++;
    }
    return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) {
        while (n-- != 0u) {
            *d++ = *s++;
        }
    } else if (d > s) {
        d += n;
        s += n;
        while (n-- != 0u) {
            *--d = *--s;                    /* overlapping, destination above source: go backwards */
        }
    }
    return dst;
}

void *memset(void *dst, int value, size_t n)
{
    unsigned char *d = dst;
    while (n-- != 0u) {
        *d++ = (unsigned char)value;
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a;
    const unsigned char *y = b;
    for (; n != 0u; n--, x++, y++) {
        if (*x != *y) {
            return (int)*x - (int)*y;
        }
    }
    return 0;
}
