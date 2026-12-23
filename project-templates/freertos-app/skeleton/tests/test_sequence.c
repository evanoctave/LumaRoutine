/* Host unit test: exits non-zero on the first failed check. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "sequence.h"

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        if ((actual) != (expected)) {                                                              \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #actual);                      \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

int main(void) {
    struct sequence_tracker tracker = {0};

    CHECK_EQ(sequence_update(&tracker, 7U), 0U); /* the first message sets the baseline */
    CHECK_EQ(sequence_update(&tracker, 8U), 0U);
    CHECK_EQ(sequence_update(&tracker, 12U), 3U); /* 9, 10 and 11 are missing */
    CHECK_EQ(sequence_update(&tracker, 13U), 0U);

    struct sequence_tracker wrapping = {0};

    CHECK_EQ(sequence_update(&wrapping, UINT32_MAX - 1U), 0U);
    CHECK_EQ(sequence_update(&wrapping, UINT32_MAX), 0U);
    CHECK_EQ(sequence_update(&wrapping, 0U), 0U);
    CHECK_EQ(sequence_update(&wrapping, 2U), 1U);

    puts("test_sequence: OK");
    return EXIT_SUCCESS;
}
