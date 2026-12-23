/* Predict each offset by hand before you run this. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

struct wasteful {
    uint8_t a;
    uint32_t b;
    uint8_t c;
    uint16_t d;
};

struct reordered {
    uint32_t b;
    uint16_t d;
    uint8_t a;
    uint8_t c;
};

struct inner {
    uint32_t x;
    uint8_t y;
};

struct outer {
    char tag;
    struct inner in;
    uint8_t z;
};

struct ptr_mix {
    char tag;
    void *ptr;
    char end;
};

struct over_aligned {
    uint8_t flags;
    _Alignas(16) uint8_t data[20];
};

/* A layout you depend on should be a compile error when it changes. */
_Static_assert(offsetof(struct wasteful, b) == 4, "unexpected padding");
_Static_assert(sizeof(struct reordered) == 8, "reordered must stay 8 bytes");

#define SHOW_T(T) \
    printf("%-20s size %2zu  align %2zu\n", #T, sizeof(T), _Alignof(T))
#define SHOW_M(T, m) \
    printf("    %-16s offset %2zu  size %2zu\n", #m, offsetof(T, m), sizeof(((T *)0)->m))

int main(void)
{
    SHOW_T(struct wasteful);
    SHOW_M(struct wasteful, a);
    SHOW_M(struct wasteful, b);
    SHOW_M(struct wasteful, c);
    SHOW_M(struct wasteful, d);
    SHOW_T(struct reordered);
    SHOW_M(struct reordered, b);
    SHOW_M(struct reordered, d);
    SHOW_M(struct reordered, a);
    SHOW_M(struct reordered, c);
    SHOW_T(struct inner);
    SHOW_T(struct outer);
    SHOW_M(struct outer, tag);
    SHOW_M(struct outer, in);
    SHOW_M(struct outer, z);
    SHOW_T(struct ptr_mix);
    SHOW_T(struct over_aligned);
    SHOW_M(struct over_aligned, data);

    struct inner pair[2];
    printf("array stride of struct inner: %td bytes\n",
           (char *)&pair[1] - (char *)&pair[0]);
    return 0;
}
