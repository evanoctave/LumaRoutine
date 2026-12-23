/**
 * @file utest.h
 * @brief Single-header unit-test framework for C11. No dependencies, no heap, no macros that
 *        need compiler extensions; builds clean with -Wall -Wextra -Wpedantic -Werror on gcc
 *        and clang (Linux, macOS).
 *
 * Usage:
 * @code
 *   #include "utest.h"
 *
 *   TEST(ring_starts_empty) {
 *       ring_t r; ring_init(&r);
 *       EXPECT_TRUE(ring_is_empty(&r));
 *       EXPECT_EQ_INT(0, ring_count(&r));
 *   }
 *
 *   int main(void) {
 *       RUN_TEST(ring_starts_empty);
 *       return UTEST_REPORT();          // 0 when every check passed, 1 otherwise
 *   }
 * @endcode
 *
 * EXPECT_* records a failure and continues; ASSERT_* records it and returns from the test
 * (use it when continuing would dereference something invalid).
 *
 * Licence: MIT, see LICENSE-utest next to this file.
 */
#ifndef VENDORED_UTEST_H
#define VENDORED_UTEST_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct utest_state {
    unsigned checks;          /* assertions evaluated */
    unsigned failures;        /* assertions failed */
    unsigned tests;           /* tests run */
    unsigned tests_failed;    /* tests with >= 1 failed assertion */
    unsigned failures_before; /* failures when the current test started */
};

/* One state per translation unit: a test executable is normally one .c file including this
 * header. `static` keeps the header include-safe without a separate .c file. */
static struct utest_state utest_g;

static inline void utest_note_(const char *file, int line, const char *msg)
{
    utest_g.failures++;
    fprintf(stderr, "    FAIL %s:%d: %s\n", file, line, msg);
}

static inline void utest_check_ll_(int ok, const char *file, int line, const char *ea,
                                   const char *eb, long long a, long long b)
{
    utest_g.checks++;
    if (!ok) {
        utest_g.failures++;
        fprintf(stderr, "    FAIL %s:%d: expected %s == %s, got %lld vs %lld\n",
                file, line, ea, eb, a, b);
    }
}

static inline void utest_check_ull_(int ok, const char *file, int line, const char *ea,
                                    const char *eb, unsigned long long a, unsigned long long b)
{
    utest_g.checks++;
    if (!ok) {
        utest_g.failures++;
        fprintf(stderr, "    FAIL %s:%d: expected %s == %s, got 0x%llX (%llu) vs 0x%llX (%llu)\n",
                file, line, ea, eb, a, a, b, b);
    }
}

static inline int utest_check_str_(const char *file, int line, const char *ea, const char *eb,
                                   const char *a, const char *b)
{
    int ok = (a != NULL) && (b != NULL) && (strcmp(a, b) == 0);
    utest_g.checks++;
    if (!ok) {
        utest_g.failures++;
        fprintf(stderr, "    FAIL %s:%d: expected %s == %s, got \"%s\" vs \"%s\"\n",
                file, line, ea, eb, a ? a : "(null)", b ? b : "(null)");
    }
    return ok;
}

static inline int utest_check_mem_(const char *file, int line, const char *ea, const char *eb,
                                   const void *a, const void *b, size_t n)
{
    const unsigned char *pa = (const unsigned char *)a;
    const unsigned char *pb = (const unsigned char *)b;
    utest_g.checks++;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) {
            utest_g.failures++;
            fprintf(stderr, "    FAIL %s:%d: %s and %s differ at byte %zu: 0x%02X vs 0x%02X\n",
                    file, line, ea, eb, i, (unsigned)pa[i], (unsigned)pb[i]);
            return 0;
        }
    }
    return 1;
}

static inline int utest_check_near_(const char *file, int line, const char *ea, const char *eb,
                                    double a, double b, double eps)
{
    double d = (a > b) ? (a - b) : (b - a);
    int ok = (d <= eps);
    utest_g.checks++;
    if (!ok) {
        utest_g.failures++;
        fprintf(stderr, "    FAIL %s:%d: expected %s ~= %s (+/- %g), got %.9g vs %.9g\n",
                file, line, ea, eb, eps, a, b);
    }
    return ok;
}

static inline void utest_run_(const char *name, void (*fn)(void))
{
    utest_g.tests++;
    utest_g.failures_before = utest_g.failures;
    fn();
    if (utest_g.failures != utest_g.failures_before) {
        utest_g.tests_failed++;
        fprintf(stderr, "[ FAILED ] %s\n", name);
    } else {
        printf("[   ok   ] %s\n", name);
    }
}

static inline int utest_report_(void)
{
    printf("%u tests, %u checks, %u failed checks, %u failed tests\n",
           utest_g.tests, utest_g.checks, utest_g.failures, utest_g.tests_failed);
    return (utest_g.failures == 0u) ? 0 : 1;
}

#define TEST(name)      static void name(void)
#define RUN_TEST(name)  utest_run_(#name, name)
#define UTEST_REPORT()  utest_report_()

/* ---- non-fatal expectations ------------------------------------------------------------ */
#define EXPECT_TRUE(cond) \
    do { utest_g.checks++; if (!(cond)) { utest_note_(__FILE__, __LINE__, "expected true: " #cond); } } while (0)
#define EXPECT_FALSE(cond) \
    do { utest_g.checks++; if (cond) { utest_note_(__FILE__, __LINE__, "expected false: " #cond); } } while (0)
#define EXPECT_EQ_INT(a, b) \
    do { long long ua_ = (long long)(a), ub_ = (long long)(b); \
         utest_check_ll_(ua_ == ub_, __FILE__, __LINE__, #a, #b, ua_, ub_); } while (0)
#define EXPECT_EQ_UINT(a, b) \
    do { unsigned long long ua_ = (unsigned long long)(a), ub_ = (unsigned long long)(b); \
         utest_check_ull_(ua_ == ub_, __FILE__, __LINE__, #a, #b, ua_, ub_); } while (0)
#define EXPECT_EQ_PTR(a, b) \
    do { const void *ua_ = (const void *)(a), *ub_ = (const void *)(b); utest_g.checks++; \
         if (ua_ != ub_) { utest_note_(__FILE__, __LINE__, "expected same pointer: " #a " == " #b); } } while (0)
#define EXPECT_NULL(p) \
    do { utest_g.checks++; if ((p) != NULL) { utest_note_(__FILE__, __LINE__, "expected NULL: " #p); } } while (0)
#define EXPECT_NOT_NULL(p) \
    do { utest_g.checks++; if ((p) == NULL) { utest_note_(__FILE__, __LINE__, "expected non-NULL: " #p); } } while (0)
#define EXPECT_EQ_STR(a, b)        (void)utest_check_str_(__FILE__, __LINE__, #a, #b, (a), (b))
#define EXPECT_EQ_MEM(a, b, n)     (void)utest_check_mem_(__FILE__, __LINE__, #a, #b, (a), (b), (n))
#define EXPECT_NEAR(a, b, eps)     (void)utest_check_near_(__FILE__, __LINE__, #a, #b, (double)(a), (double)(b), (double)(eps))

/* ---- fatal assertions: leave the current test on failure -------------------------------- */
#define ASSERT_TRUE(cond) \
    do { utest_g.checks++; if (!(cond)) { utest_note_(__FILE__, __LINE__, "assert true: " #cond); return; } } while (0)
#define ASSERT_FALSE(cond) \
    do { utest_g.checks++; if (cond) { utest_note_(__FILE__, __LINE__, "assert false: " #cond); return; } } while (0)
#define ASSERT_NOT_NULL(p) \
    do { utest_g.checks++; if ((p) == NULL) { utest_note_(__FILE__, __LINE__, "assert non-NULL: " #p); return; } } while (0)
#define ASSERT_EQ_INT(a, b) \
    do { long long ua_ = (long long)(a), ub_ = (long long)(b); \
         utest_check_ll_(ua_ == ub_, __FILE__, __LINE__, #a, #b, ua_, ub_); \
         if (ua_ != ub_) { return; } } while (0)
#define ASSERT_EQ_UINT(a, b) \
    do { unsigned long long ua_ = (unsigned long long)(a), ub_ = (unsigned long long)(b); \
         utest_check_ull_(ua_ == ub_, __FILE__, __LINE__, #a, #b, ua_, ub_); \
         if (ua_ != ub_) { return; } } while (0)
#define ASSERT_EQ_STR(a, b) \
    do { if (!utest_check_str_(__FILE__, __LINE__, #a, #b, (a), (b))) { return; } } while (0)
#define ASSERT_EQ_MEM(a, b, n) \
    do { if (!utest_check_mem_(__FILE__, __LINE__, #a, #b, (a), (b), (n))) { return; } } while (0)

#endif /* VENDORED_UTEST_H */
