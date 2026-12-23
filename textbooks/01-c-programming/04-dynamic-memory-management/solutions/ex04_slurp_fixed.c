/**
 * @file ex04_slurp_fixed.c
 * @brief Exercise 4: the corrected slurp() with tests for each defect of the original.
 *
 * Allocation goes through the counting allocator so the tests can prove there is no leak
 * on any path, including injected allocation failures.
 */
#include "cnt_alloc.h"
#include "utest.h"

#include <stdio.h>
#include <string.h>

/**
 * Read everything from @p in and return it as one NUL-terminated heap string.
 *
 * @return the string (caller owns it and releases it with cnt_free), or NULL if @p in is
 *         NULL or memory ran out. An empty input yields an empty string, not NULL, so
 *         that NULL always means "error".
 */
static char *slurp(FILE *in)
{
    size_t len = 0;
    size_t cap = 16;
    char line[64];
    char *buf = NULL;

    if (in == NULL) {
        return NULL;
    }
    buf = cnt_malloc(cap);
    if (buf == NULL) { /* defect 1: the original never checked */
        return NULL;
    }
    while (fgets(line, sizeof line, in) != NULL) {
        size_t n = strlen(line);
        /* Invariant wanted after the copy: len + n + 1 <= cap (the + 1 is the NUL the
         * original forgot, defect 4). One doubling is not always enough (defect 3). */
        if (n + 1u > cap - len) {
            size_t new_cap = cap;
            while (n + 1u > new_cap - len) {
                if (new_cap > SIZE_MAX / 2u) {
                    goto fail; /* doubling would overflow */
                }
                new_cap *= 2u;
            }
            char *grown = cnt_realloc(buf, new_cap); /* defect 2: never buf = realloc(buf) */
            if (grown == NULL) {
                goto fail;
            }
            buf = grown;
            cap = new_cap;
        }
        memcpy(buf + len, line, n);
        len += n;
    }
    buf[len] = '\0'; /* in bounds: the loop kept len + 1 <= cap */
    return buf;      /* defect 5: the original returned NULL here for len == 0 and leaked */

fail:
    cnt_free(buf); /* the old block is still ours when realloc fails */
    return NULL;
}

/* tmpfile() is ISO C, so this works on every hosted platform. */
static FILE *file_with(const char *text)
{
    FILE *f = tmpfile();
    if (f != NULL) {
        fputs(text, f);
        rewind(f);
    }
    return f;
}

TEST(joins_lines_and_terminates)
{
    cnt_reset();
    FILE *f = file_with("one\ntwo\nthree\n");
    ASSERT_NOT_NULL(f);
    char *s = slurp(f);
    fclose(f);
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("one\ntwo\nthree\n", s);
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(empty_input_is_an_empty_string_not_a_leak)
{
    cnt_reset();
    FILE *f = file_with("");
    ASSERT_NOT_NULL(f);
    char *s = slurp(f);
    fclose(f);
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("", s);
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(first_line_longer_than_twice_the_initial_capacity)
{
    /* 63 characters arrive in one fgets() call while cap is 16: one doubling gives 32. */
    char text[64];
    memset(text, 'x', 62);
    text[62] = '\n';
    text[63] = '\0';
    cnt_reset();
    FILE *f = file_with(text);
    ASSERT_NOT_NULL(f);
    char *s = slurp(f);
    fclose(f);
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR(text, s);
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(length_exactly_equal_to_capacity_still_has_room_for_nul)
{
    cnt_reset();
    FILE *f = file_with("0123456789abcdef"); /* 16 characters, initial cap is 16 */
    ASSERT_NOT_NULL(f);
    char *s = slurp(f);
    fclose(f);
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_UINT(16, strlen(s));
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(every_allocation_failure_returns_null_without_leaking)
{
    char text[200];
    memset(text, 'y', sizeof text - 1u);
    text[sizeof text - 1u] = '\0';

    cnt_reset();
    FILE *f = file_with(text);
    ASSERT_NOT_NULL(f);
    char *s = slurp(f);
    ASSERT_NOT_NULL(s);
    long attempts = cnt_attempts();
    cnt_free(s);
    ASSERT_TRUE(attempts >= 3); /* the initial malloc plus several reallocs */

    for (long nth = 0; nth < attempts; nth++) {
        rewind(f);
        cnt_reset();
        cnt_fail_after(nth);
        EXPECT_NULL(slurp(f));
        EXPECT_EQ_INT(0, cnt_live());
    }
    fclose(f);
}

int main(void)
{
    RUN_TEST(joins_lines_and_terminates);
    RUN_TEST(empty_input_is_an_empty_string_not_a_leak);
    RUN_TEST(first_line_longer_than_twice_the_initial_capacity);
    RUN_TEST(length_exactly_equal_to_capacity_still_has_room_for_nul);
    RUN_TEST(every_allocation_failure_returns_null_without_leaking);
    return UTEST_REPORT();
}
