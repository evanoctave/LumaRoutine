/*
 * test_lab.c - do not edit. Usage: test_lab <name>
 * Exit status 0 means that the named function met every check.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "integer_bugs.h"

static int failures;

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            printf("    check failed, line %d: %s\n", __LINE__, #cond);  \
            failures++;                                                  \
        }                                                                \
    } while (0)

/* Exact-size heap copy, so that AddressSanitizer sees any stray access. */
static void *exact_copy(const void *src, size_t n)
{
    void *p = malloc(n ? n : 1);
    if (p == NULL) {
        exit(2);
    }
    if (n != 0) {
        memcpy(p, src, n);
    }
    return p;
}

static void test_area(void)
{
    CHECK(lab_area_u16(3, 4) == 12u);
    CHECK(lab_area_u16(65535, 65535) == 4294836225u);
    CHECK(lab_area_u16(0, 65535) == 0u);
}

static void test_midpoint(void)
{
    CHECK(lab_midpoint(2, 8) == 5);
    CHECK(lab_midpoint(2, 7) == 4);
    CHECK(lab_midpoint(-7, -2) == -5);
    CHECK(lab_midpoint(INT_MAX - 2, INT_MAX) == INT_MAX - 1);
    CHECK(lab_midpoint(INT_MIN, INT_MIN + 3) == INT_MIN + 1);
    CHECK(lab_midpoint(INT_MIN, INT_MAX) == -1);
}

static void test_be32(void)
{
    const uint8_t a[4] = {0x12, 0x34, 0x56, 0x78};
    const uint8_t b[4] = {0xFE, 0xDC, 0xBA, 0x98};
    CHECK(lab_load_be32(a) == 0x12345678u);
    CHECK(lab_load_be32(b) == 0xFEDCBA98u);
}

static void trim_case(const char *text, size_t n, size_t want)
{
    char *s = exact_copy(text, n);
    size_t got = lab_trimmed_length(s, n);
    if (got != want) {
        printf("    trimmed_length(\"%.*s\", %zu) = %zu, want %zu\n",
               (int)n, text, n, got, want);
        failures++;
    }
    free(s);
}

static void test_trim(void)
{
    trim_case("abc  \n", 6, 3);
    trim_case("abc", 3, 3);
    trim_case("x", 1, 1);
    trim_case("   ", 3, 0);
    trim_case("", 0, 0);
}

static void test_deadline(void)
{
    CHECK(!lab_deadline_passed(1050, 1000, 100));
    CHECK(lab_deadline_passed(1100, 1000, 100));
    CHECK(!lab_deadline_passed(UINT32_MAX - 5, UINT32_MAX - 10, 100));
    CHECK(!lab_deadline_passed(20, UINT32_MAX - 10, 100));
    CHECK(lab_deadline_passed(89, UINT32_MAX - 10, 100));
    CHECK(lab_deadline_passed(5, 5, 0));
}

static void test_record(void)
{
    CHECK(lab_record_in_bounds(100, 4, 8, 0));
    CHECK(lab_record_in_bounds(100, 4, 8, 11));
    CHECK(!lab_record_in_bounds(100, 4, 8, 12));
    CHECK(!lab_record_in_bounds(3, 4, 1, 0));
    CHECK(!lab_record_in_bounds(100, 4, 0, 0));
    CHECK(!lab_record_in_bounds(100, 4, 8, SIZE_MAX));
    CHECK(!lab_record_in_bounds(100, 4, SIZE_MAX / 2 + 1, 1));
    CHECK(!lab_record_in_bounds(100, SIZE_MAX, 8, 0));
    CHECK(lab_record_in_bounds(SIZE_MAX, 0, 1, SIZE_MAX - 1));
}

static void alloc_must_fail(size_t header, size_t count, size_t size)
{
    void *p = lab_alloc_records(header, count, size);
    if (p != NULL) {
        printf("    alloc(%zu, %zu, %zu) returned a block, want NULL\n",
               header, count, size);
        failures++;
        free(p);
    }
}

static void test_alloc(void)
{
    void *p = lab_alloc_records(16, 10, 8);
    CHECK(p != NULL);
    if (p != NULL) {
        memset(p, 0, 16 + 10 * 8);
    }
    free(p);
    alloc_must_fail(16, SIZE_MAX / 8 + 1, 8);
    alloc_must_fail(SIZE_MAX, 1, 1);
    alloc_must_fail(2, SIZE_MAX, 1);
}

static void test_sum(void)
{
    const int32_t small[] = {1, -2, 3};
    const int32_t high[] = {INT32_MAX, INT32_MAX};
    const int32_t low[] = {INT32_MIN, -1};
    const int32_t back[] = {INT32_MAX, 1, -1};
    CHECK(lab_sum_sat(small, 3) == 2);
    CHECK(lab_sum_sat(small, 0) == 0);
    CHECK(lab_sum_sat(high, 2) == INT32_MAX);
    CHECK(lab_sum_sat(low, 2) == INT32_MIN);
    CHECK(lab_sum_sat(back, 3) == INT32_MAX);
}

static void test_histogram(void)
{
    const unsigned char bytes[] = {0xFF, 0x80, 'A', 'A', 0x00};
    char *s = exact_copy(bytes, sizeof bytes);
    uint32_t *hist = calloc(256, sizeof *hist);
    if (hist == NULL) {
        exit(2);
    }
    lab_histogram(s, sizeof bytes, hist);
    CHECK(hist[0xFF] == 1);
    CHECK(hist[0x80] == 1);
    CHECK(hist['A'] == 2);
    CHECK(hist[0] == 1);
    free(hist);
    free(s);
}

static void test_ring(void)
{
    CHECK(lab_ring_used(0, 0) == 0);
    CHECK(lab_ring_used(10, 3) == 7);
    CHECK(lab_ring_used(2, 250) == 8);
    CHECK(lab_ring_used(254, 255) == 255);
}

static void test_limit(void)
{
    CHECK(lab_over_limit(101, 100));
    CHECK(!lab_over_limit(100, 100));
    CHECK(!lab_over_limit(-5, 100));
    CHECK(!lab_over_limit(INT_MAX, UINT_MAX));
    CHECK(!lab_over_limit(-1, UINT_MAX));
}

static void test_ticks(void)
{
    CHECK(lab_ticks_to_us(1000, 1000) == 1000000u);
    CHECK(lab_ticks_to_us(5000000, 1000) == UINT64_C(5000000000));
    CHECK(lab_ticks_to_us(UINT32_MAX, 1) == UINT64_C(4294967295000000));
    CHECK(lab_ticks_to_us(1, 3) == 333333u);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } tests[] = {
        {"area", test_area},       {"midpoint", test_midpoint},
        {"be32", test_be32},       {"trim", test_trim},
        {"deadline", test_deadline}, {"record", test_record},
        {"alloc", test_alloc},     {"sum", test_sum},
        {"histogram", test_histogram}, {"ring", test_ring},
        {"limit", test_limit},     {"ticks", test_ticks},
    };

    for (size_t i = 0; argc == 2 && i < sizeof tests / sizeof tests[0]; i++) {
        if (strcmp(argv[1], tests[i].name) == 0) {
            tests[i].run();
            return failures != 0;
        }
    }
    fprintf(stderr, "usage: %s <test name>\n", argv[0]);
    return 2;
}
