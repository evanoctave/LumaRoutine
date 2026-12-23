/*
 * 02_pointer_arithmetic.c - arithmetic is counted in elements, not bytes.
 *
 * p + n produces the address n elements further on: the byte address advances by
 * n * sizeof(*p). The result is only defined while it stays inside the array object or
 * exactly one element past its end.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

struct sample {
    uint32_t timestamp_ms;
    int16_t  reading;
    uint8_t  channel;
    /* one padding byte here so that sizeof(struct sample) is a multiple of 4 */
};

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

int main(void)
{
    char          c[4] = {'a', 'b', 'c', 'd'};
    int32_t       v[4] = {10, 20, 30, 40};
    double        d[4] = {1.0, 2.0, 3.0, 4.0};
    struct sample s[4] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};

    /* Same "+ 1", four different byte distances. Converting to char * lets us measure
     * the distance in bytes, because sizeof(char) is 1 by definition. */
    printf("char:          +1 moves %td byte(s)\n", (char *)(c + 1) - (char *)c);
    printf("int32_t:       +1 moves %td byte(s)\n", (char *)(v + 1) - (char *)v);
    printf("double:        +1 moves %td byte(s)\n", (char *)(d + 1) - (char *)d);
    printf("struct sample: +1 moves %td byte(s)\n", (char *)(s + 1) - (char *)s);

    /* Subscripting is defined as pointer arithmetic: v[i] is *(v + i). */
    int32_t *p = v;
    printf("v[2]=%d  *(v + 2)=%d  *(p + 2)=%d  p[2]=%d  2[v]=%d\n",
           (int)v[2], (int)*(v + 2), (int)*(p + 2), (int)p[2], (int)2 [v]);

    /* Subtraction gives a signed element count of type ptrdiff_t (print with %td). */
    int32_t  *first = &v[0];
    int32_t  *last  = &v[3];
    ptrdiff_t n     = last - first;
    printf("last - first = %td element(s), %td byte(s)\n", n, (char *)last - (char *)first);
    printf("first - last = %td\n", first - last);

    /* One past the end: a valid pointer value to compute and compare, never to dereference.
     * It gives loops a clean end marker ("half-open range" [begin, end)). */
    const int32_t *begin = v;
    const int32_t *end   = v + ARRAY_LEN(v);
    long           sum   = 0;
    for (const int32_t *it = begin; it != end; ++it) {
        sum += *it;
    }
    printf("sum=%ld  end - begin=%td  begin < end: %d\n", sum, end - begin, begin < end);

    /* Walking backwards without ever forming a pointer before the array:
     * test first, then decrement. */
    printf("reversed:");
    for (const int32_t *it = end; it != begin;) {
        --it;
        printf(" %d", (int)*it);
    }
    printf("\n");

    return 0;
}
