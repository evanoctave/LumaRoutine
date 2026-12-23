#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

struct a { char a; short b; char c; int d; char e; };
struct b { uint8_t tag; uint64_t t; uint8_t n; void *p; };
struct c { struct { uint16_t x; uint8_t y; } in[3]; uint32_t z; uint8_t tail; };

_Static_assert(offsetof(struct a, d) == 8 && sizeof(struct a) == 16, "A");
_Static_assert(offsetof(struct c, z) == 12 && sizeof(struct c) == 20, "C");

int main(void)
{
    printf("A: %zu %zu %zu %zu %zu size %zu\n", offsetof(struct a, a), offsetof(struct a, b),
           offsetof(struct a, c), offsetof(struct a, d), offsetof(struct a, e), sizeof(struct a));
    printf("B: %zu %zu %zu %zu size %zu\n", offsetof(struct b, tag), offsetof(struct b, t),
           offsetof(struct b, n), offsetof(struct b, p), sizeof(struct b));
    printf("C: %zu %zu %zu size %zu\n", offsetof(struct c, in), offsetof(struct c, z),
           offsetof(struct c, tail), sizeof(struct c));
    return 0;
}
