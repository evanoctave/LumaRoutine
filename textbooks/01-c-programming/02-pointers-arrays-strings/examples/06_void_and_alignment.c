/*
 * 06_void_and_alignment.c - void * as "address of anything", and why converting it back
 * to a typed pointer is only safe when type and alignment are right.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Generic swap: works for any object type because it only ever touches bytes. */
static void mem_swap(void *a, void *b, size_t size)
{
    unsigned char *pa = a; /* void * converts to any object pointer without a cast */
    unsigned char *pb = b;

    for (size_t i = 0; i < size; i++) {
        unsigned char tmp = pa[i];
        pa[i]             = pb[i];
        pb[i]             = tmp;
    }
}

/* qsort's comparison callback receives two `const void *` that point at ELEMENTS.
 * The callback is the one place that knows the element type, so it converts back. */
static int compare_u16(const void *lhs, const void *rhs)
{
    const uint16_t *a = lhs;
    const uint16_t *b = rhs;

    return (*a > *b) - (*a < *b); /* avoids the overflow of `*a - *b` for wider types */
}

/* Read a little-endian uint32_t that starts at ANY byte address. memcpy has no alignment
 * requirement; a cast to uint32_t * would have (see bugs/bug_misaligned.c). */
static uint32_t load_le32(const unsigned char *p)
{
    uint32_t v;

    memcpy(&v, p, sizeof v);
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    v = ((v & 0x000000ffu) << 24) | ((v & 0x0000ff00u) << 8) | ((v & 0x00ff0000u) >> 8) |
        ((v & 0xff000000u) >> 24);
#endif
    return v;
}

int main(void)
{
    double x = 1.5, y = -2.25;
    mem_swap(&x, &y, sizeof x);
    printf("after mem_swap: x=%g y=%g\n", x, y);

    uint16_t readings[] = {512, 7, 1023, 64, 300};
    size_t   n          = sizeof readings / sizeof readings[0];
    qsort(readings, n, sizeof readings[0], compare_u16);
    printf("sorted:");
    for (size_t i = 0; i < n; i++) {
        printf(" %u", (unsigned)readings[i]);
    }
    printf("\n");

    printf("alignment: char=%zu  uint16_t=%zu  uint32_t=%zu  double=%zu  max_align_t=%zu\n",
           _Alignof(char), _Alignof(uint16_t), _Alignof(uint32_t), _Alignof(double),
           _Alignof(max_align_t));

    /* A received packet: 1-byte type, then a 32-bit little-endian value at offset 1.
     * Offset 1 is not a multiple of 4, so the value is misaligned for uint32_t. */
    const unsigned char packet[8] = {0x07, 0x78, 0x56, 0x34, 0x12, 0x00, 0x00, 0x00};
    printf("packet type=%u  value=0x%08x  (address of value %% 4 = %u)\n", (unsigned)packet[0],
           (unsigned)load_le32(packet + 1), (unsigned)((uintptr_t)(packet + 1) % 4u));

    /* NULL: the one pointer value guaranteed to compare unequal to every object. */
    const char *missing = strchr("abc", 'z');
    printf("strchr(\"abc\", 'z') is %s\n", missing == NULL ? "NULL" : missing);

    return 0;
}
