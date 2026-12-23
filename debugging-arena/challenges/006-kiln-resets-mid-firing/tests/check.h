/**
 * @file check.h
 * @brief Minimal test helpers: CHECK records a failure and continues, RUN names a test.
 *        Everything goes to stdout so that the order of the lines is the same in a terminal
 *        and in a pipe.
 *        READ-ONLY part of the challenge.
 */
#ifndef CHECK_H
#define CHECK_H

#include <stdio.h>

static int check_failures;
static int check_count;

#define CHECK(cond)                                                              \
    do {                                                                         \
        check_count++;                                                           \
        if (!(cond)) {                                                           \
            check_failures++;                                                    \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                        \
    } while (0)

#define CHECK_EQ(expected, actual)                                               \
    do {                                                                         \
        long long check_e = (long long)(expected);                               \
        long long check_a = (long long)(actual);                                 \
        check_count++;                                                           \
        if (check_e != check_a) {                                                \
            check_failures++;                                                    \
            printf("    FAIL %s:%d: %s: expected %lld, got %lld\n",              \
                   __FILE__, __LINE__, #actual, check_e, check_a);               \
        }                                                                        \
    } while (0)

#define RUN(test)                                                                \
    do {                                                                         \
        int check_before = check_failures;                                       \
        test();                                                                  \
        printf("%-4s %s\n", check_failures == check_before ? "ok" : "FAIL", #test); \
    } while (0)

static inline int check_report(void)
{
    printf("%d check(s), %d failure(s)\n", check_count, check_failures);
    return check_failures == 0 ? 0 : 1;
}

#endif /* CHECK_H */
