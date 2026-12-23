/*
 * Exercise 7 - hex_encode with an snprintf-style contract.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/**
 * Write the bytes src[0..n-1] as lowercase hexadecimal text into dst[0..dst_size-1].
 * Only whole bytes (two characters) are written; the output is NUL-terminated whenever
 * dst_size > 0.
 * @return the number of characters the complete encoding needs, 2*n, excluding the
 *         terminator. The output was truncated iff the return value >= dst_size.
 */
size_t hex_encode(char *dst, size_t dst_size, const uint8_t *src, size_t n)
{
    static const char digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                                    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    size_t w = 0;

    if (dst_size > 0) {
        /* A pair needs w + 2 characters plus the terminator: w + 3 <= dst_size.
         * Written as `dst_size - w >= 3` it cannot overflow, because w < dst_size. */
        for (size_t i = 0; i < n && dst_size - w >= 3; i++) {
            dst[w++] = digits[src[i] >> 4];
            dst[w++] = digits[src[i] & 0x0Fu];
        }
        dst[w] = '\0';
    }
    return 2 * n;
}

static int check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL: %s\n", what);
    }
    return cond ? 0 : 1;
}

int main(void)
{
    static const uint8_t data[] = {0x00, 0x7F, 0x80, 0xFF, 0x1A};
    int                  failures = 0;
    char                 out[11];

    memset(out, '#', sizeof out);
    failures += check(hex_encode(out, sizeof out, data, 5) == 10, "returns 2n");
    failures += check(strcmp(out, "007f80ff1a") == 0, "exact fit (10 chars + NUL in 11)");

    memset(out, '#', sizeof out);
    failures += check(hex_encode(out, 10, data, 5) == 10, "truncated: still returns 2n");
    failures += check(strcmp(out, "007f80ff") == 0, "truncated to whole bytes");
    failures += check(out[9] == '#' && out[10] == '#', "nothing written past the pairs + NUL");

    memset(out, '#', sizeof out);
    failures += check(hex_encode(out, 2, data, 5) == 10 && out[0] == '\0', "size 2: no room");
    failures += check(hex_encode(out, 1, data, 5) == 10 && out[0] == '\0', "size 1");
    failures += check(hex_encode(out, 3, data, 5) == 10 && strcmp(out, "00") == 0, "size 3");

    memset(out, '#', sizeof out);
    failures += check(hex_encode(out, 0, data, 5) == 10 && out[0] == '#', "size 0 writes nothing");
    failures += check(hex_encode(NULL, 0, data, 5) == 10, "size 0 allows NULL dst");
    failures += check(hex_encode(out, sizeof out, data, 0) == 0 && out[0] == '\0', "n == 0");

    puts(failures == 0 ? "ex07: PASS" : "ex07: FAIL");
    return failures == 0 ? 0 : 1;
}
