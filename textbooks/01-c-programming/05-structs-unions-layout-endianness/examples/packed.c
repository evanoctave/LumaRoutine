/* Packed layout, and the two safe ways to reach a misaligned member. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct natural {
    uint8_t type;
    uint32_t value;
    uint16_t crc;
};

struct __attribute__((packed)) squeezed {
    uint8_t type;
    uint32_t value;
    uint16_t crc;
};

_Static_assert(sizeof(struct squeezed) == 7, "packed: no padding at all");

static void add_one(uint32_t *p) { *p += 1u; }

int main(void)
{
    printf("natural : size %zu, align %zu, value at %zu\n", sizeof(struct natural),
           _Alignof(struct natural), offsetof(struct natural, value));
    printf("squeezed: size %zu, align %zu, value at %zu\n", sizeof(struct squeezed),
           _Alignof(struct squeezed), offsetof(struct squeezed, value));

    struct squeezed s = {.type = 1, .value = 41, .crc = 0};

    /* Safe: direct member access, the compiler emits a suitable sequence. */
    s.value += 0u;

    /* Safe: copy to an aligned object, operate, copy back.
     * NOT safe: add_one(&s.value) passes a misaligned uint32_t pointer. */
    uint32_t tmp = s.value;
    add_one(&tmp);
    s.value = tmp;

    /* Safe: memcpy takes void pointers and assumes no alignment. */
    uint32_t copy;
    memcpy(&copy, (const unsigned char *)&s + offsetof(struct squeezed, value), sizeof copy);
    printf("value = %u, via memcpy = %u\n", (unsigned)s.value, (unsigned)copy);
    return 0;
}
