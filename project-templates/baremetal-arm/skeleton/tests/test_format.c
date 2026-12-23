#include <stdio.h>
#include <string.h>

#include "format.h"

static int failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            (void)printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                           \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

int main(void) { // NOLINT(readability-function-cognitive-complexity)
    char buf[11];

    CHECK(format_u32(0u, buf, sizeof buf) == 1 && strcmp(buf, "0") == 0);
    CHECK(format_u32(1005u, buf, sizeof buf) == 4 && strcmp(buf, "1005") == 0);
    CHECK(format_u32(UINT32_MAX, buf, sizeof buf) == 10 && strcmp(buf, "4294967295") == 0);

    CHECK(format_u32(42u, buf, 3) == 2 && strcmp(buf, "42") == 0); /* exact fit */
    buf[0] = 'x';
    CHECK(format_u32(42u, buf, 2) == 0 && buf[0] == '\0'); /* no room for the NUL */
    buf[0] = 'x';
    CHECK(format_u32(42u, buf, 0) == 0 && buf[0] == 'x'); /* must not write at all */

    (void)printf("test_format: %s\n", failures == 0 ? "ok" : "FAILED");
    return failures == 0 ? 0 : 1;
}
