/* Wire: type (1), count (1), then count big-endian uint32 values. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define MAX_VALUES 8u

struct samples {
    uint8_t type;
    uint8_t count;
    uint32_t value[MAX_VALUES];
};

static int parse_samples(const uint8_t *rx, size_t len, struct samples *out)
{
    if (len < 2) {
        return -1;
    }
    size_t count = rx[1];
    if (count > MAX_VALUES || len - 2 < 4 * count) {
        return -1;
    }
    struct samples s = {.type = rx[0], .count = (uint8_t)count};
    for (size_t i = 0; i < count; i++) {
        const uint8_t *p = rx + 2 + 4 * i;
        s.value[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                     ((uint32_t)p[2] << 8) | (uint32_t)p[3];
    }
    *out = s;
    return 0;
}

int main(void)
{
    const uint8_t ok[] = {7, 2, 0, 0, 1, 0, 0xFF, 0, 0, 1};
    struct samples s;
    assert(parse_samples(ok, sizeof ok, &s) == 0);
    assert(s.type == 7 && s.count == 2 && s.value[0] == 256 && s.value[1] == 0xFF000001u);
    assert(parse_samples(ok, sizeof ok - 1, &s) == -1);
    const uint8_t huge[] = {7, 255};
    assert(parse_samples(huge, sizeof huge, &s) == -1);
    printf("ex07 ok\n");
    return 0;
}
