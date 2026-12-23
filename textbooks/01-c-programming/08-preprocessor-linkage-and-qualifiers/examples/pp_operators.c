/* #, ##, two-level expansion, variadic macros, predefined macros. */
#include <stdio.h>

#define BOARD_REV 3

#define STR_RAW(x) #x           /* stringifies the tokens as written        */
#define STR(x) STR_RAW(x)       /* expands x first, then stringifies        */

#define CAT_RAW(a, b) a##b
#define CAT(a, b) CAT_RAW(a, b)

/* C11 requires at least one argument for "...", so the format string is part
 * of __VA_ARGS__ and LOG("hello") stays valid. */
#define LOG(...)                                        \
    do {                                                \
        printf("%s:%d %s: ", __FILE__, __LINE__, __func__); \
        printf(__VA_ARGS__);                            \
        putchar('\n');                                  \
    } while (0)

#define CHECK(cond)                                     \
    do {                                                \
        if (!(cond)) {                                  \
            LOG("check failed: %s", #cond);             \
        }                                               \
    } while (0)

int main(void)
{
    int CAT_RAW(rev_, BOARD_REV) = 1; /* declares rev_BOARD_REV */
    int CAT(rev_, BOARD_REV) = 2;     /* declares rev_3         */

    printf("STR_RAW(BOARD_REV) = \"%s\"\n", STR_RAW(BOARD_REV));
    printf("STR(BOARD_REV)     = \"%s\"\n", STR(BOARD_REV));
    printf("rev_BOARD_REV = %d, rev_3 = %d\n", rev_BOARD_REV, rev_3);

    LOG("hello");
    LOG("rev=%d", BOARD_REV);
    CHECK(rev_3 == 3);
    return 0;
}
