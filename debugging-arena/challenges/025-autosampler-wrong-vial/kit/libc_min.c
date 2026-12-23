/* The compiler may emit calls to these even in freestanding code (struct initialisation,
 * struct copies); with -nostdlib something has to provide them. */
#include <stddef.h>

void *memset(void *dst, int value, size_t n)
{
    unsigned char *d = dst;
    while (n-- != 0) {
        *d++ = (unsigned char)value;
    }
    return dst;
}

void *memcpy(void *restrict dst, const void *restrict src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n-- != 0) {
        *d++ = *s++;
    }
    return dst;
}
