/*
 * bug_conversions.c - DELIBERATE BUGS with fully DEFINED behaviour.
 *
 * No sanitizer in its default configuration complains about any of these;
 * compiler warnings find some of them. Build with `make warnings`, run with
 * `make bugs`.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    int temperature = -5;
    unsigned limit = 100;
    if (temperature > limit) {
        printf("1. -5 is over the limit of 100\n");
    }

    uint8_t mask = 0xF0;
    if (~mask != 0x0F) {
        printf("2. ~0xF0 is not 0x0F\n");
    }

    size_t used = strlen("abcdefgh");
    size_t capacity = 6;
    if (capacity - used > 0) {
        printf("3. there is room left (%zu bytes of it)\n", capacity - used);
    }

    int32_t big = 70000;
    uint16_t stored = big;
    printf("4. stored %u instead of 70000\n", (unsigned)stored);

    uint32_t seconds = 5000000;
    uint64_t microseconds = seconds * 1000000u;
    printf("5. microseconds = %llu\n", (unsigned long long)microseconds);
    return 0;
}
