#include "format.h"

size_t format_u32(uint32_t value, char *buf, size_t buf_size) {
    char reversed[10]; /* UINT32_MAX has 10 digits */
    size_t n = 0;

    do {
        reversed[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);

    if (buf_size <= n) {
        if (buf_size > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
    for (size_t i = 0; i < n; ++i) {
        buf[i] = reversed[n - 1 - i];
    }
    buf[n] = '\0';
    return n;
}
