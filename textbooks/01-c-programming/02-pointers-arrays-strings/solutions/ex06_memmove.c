/*
 * Exercise 6 - memmove from scratch.
 *
 * Copy direction is chosen so that every source byte is read before it is overwritten:
 * destination below source -> copy low to high; destination above source -> high to low.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void *my_memmove(void *dst, const void *src, size_t n)
{
    unsigned char       *d = dst;
    const unsigned char *s = src;

    /* `d < s` on pointers into different objects is undefined (C11 6.5.8p5), and a
     * memmove must work for unrelated objects too. Comparing the addresses as integers
     * is implementation-defined instead, and is correct on every flat-address-space
     * platform this repository targets. */
    if ((uintptr_t)d < (uintptr_t)s) {
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if ((uintptr_t)d > (uintptr_t)s) {
        for (size_t i = n; i > 0; i--) { /* i-1 runs n-1 .. 0; no unsigned wrap */
            d[i - 1] = s[i - 1];
        }
    }
    return dst;
}

static int check_case(size_t dst_off, size_t src_off, size_t n)
{
    char mine[32], ref[32];

    for (size_t i = 0; i < sizeof mine; i++) {
        mine[i] = ref[i] = (char)('a' + (int)(i % 26u));
    }
    void *ret = my_memmove(mine + dst_off, mine + src_off, n);
    memmove(ref + dst_off, ref + src_off, n);

    if (ret != mine + dst_off || memcmp(mine, ref, sizeof mine) != 0) {
        printf("FAIL: dst_off=%zu src_off=%zu n=%zu\n", dst_off, src_off, n);
        return 1;
    }
    return 0;
}

int main(void)
{
    int failures = 0;

    /* Every combination of offsets and lengths that stays inside a 32-byte buffer and
     * moves at most 12 bytes: disjoint, overlapping both ways, identical, zero length. */
    for (size_t d = 0; d <= 20; d++) {
        for (size_t s = 0; s <= 20; s++) {
            for (size_t n = 0; n <= 12; n++) {
                failures += check_case(d, s, n);
            }
        }
    }

    /* Unrelated objects, and a non-char element type. */
    uint32_t from[4] = {1u, 2u, 3u, 0xFFFFFFFFu};
    uint32_t to[4]   = {0u, 0u, 0u, 0u};
    my_memmove(to, from, sizeof from);
    if (memcmp(to, from, sizeof from) != 0) {
        puts("FAIL: separate objects");
        failures++;
    }

    puts(failures == 0 ? "ex06: PASS" : "ex06: FAIL");
    return failures == 0 ? 0 : 1;
}
