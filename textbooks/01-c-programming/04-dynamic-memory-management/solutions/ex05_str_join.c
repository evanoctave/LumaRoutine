/**
 * @file ex05_str_join.c
 * @brief Exercise 5: str_join() - callee-allocates, one allocation, overflow-safe.
 */
#include "cnt_alloc.h"
#include "utest.h"

#include <string.h>

/**
 * Concatenate @p count strings, inserting @p sep between neighbours.
 *
 * @param parts  array of @p count non-NULL strings (borrowed).
 * @param sep    separator (borrowed); NULL means "no separator".
 * @return a new NUL-terminated string owned by the caller (release with cnt_free), or NULL
 *         if an argument is invalid, the total length overflows size_t, or memory ran out.
 *         count == 0 yields an allocated empty string.
 */
static char *str_join(const char *const *parts, size_t count, const char *sep)
{
    if (parts == NULL && count != 0u) {
        return NULL;
    }
    size_t sep_len = (sep != NULL) ? strlen(sep) : 0u;

    /* Pass 1: total length, with every addition checked. */
    size_t total = 1u; /* the terminating NUL */
    for (size_t i = 0; i < count; i++) {
        if (parts[i] == NULL) {
            return NULL;
        }
        size_t add = strlen(parts[i]) + ((i + 1u < count) ? sep_len : 0u);
        if (add < sep_len || add > SIZE_MAX - total) {
            return NULL; /* the sum would wrap */
        }
        total += add;
    }

    /* Exactly one allocation, of exactly the size needed. */
    char *out = cnt_malloc(total);
    if (out == NULL) {
        return NULL;
    }

    /* Pass 2: copy. memcpy with known lengths; no strcat rescanning from the start. */
    char *cursor = out;
    for (size_t i = 0; i < count; i++) {
        size_t n = strlen(parts[i]);
        memcpy(cursor, parts[i], n);
        cursor += n;
        if (i + 1u < count && sep_len != 0u) {
            memcpy(cursor, sep, sep_len);
            cursor += sep_len;
        }
    }
    *cursor = '\0';
    return out;
}

TEST(joins_with_separator)
{
    const char *const parts[] = {"usr", "local", "bin"};
    cnt_reset();
    char *s = str_join(parts, 3, "/");
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("usr/local/bin", s);
    EXPECT_EQ_INT(1, cnt_attempts()); /* one allocation, not one per part */
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(single_part_has_no_separator)
{
    const char *const parts[] = {"alone"};
    cnt_reset();
    char *s = str_join(parts, 1, ", ");
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("alone", s);
    cnt_free(s);
}

TEST(zero_parts_is_an_owned_empty_string)
{
    cnt_reset();
    char *s = str_join(NULL, 0, ",");
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("", s);
    EXPECT_EQ_INT(1, cnt_live()); /* really allocated: the caller may always cnt_free it */
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(empty_parts_and_null_separator)
{
    const char *const parts[] = {"", "a", "", "b"};
    cnt_reset();
    char *s = str_join(parts, 4, "-");
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("-a--b", s);
    cnt_free(s);
    s = str_join(parts, 4, NULL);
    ASSERT_NOT_NULL(s);
    EXPECT_EQ_STR("ab", s);
    cnt_free(s);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(invalid_arguments_allocate_nothing)
{
    const char *const parts[] = {"a", NULL, "c"};
    cnt_reset();
    EXPECT_NULL(str_join(parts, 3, ","));
    EXPECT_NULL(str_join(NULL, 2, ","));
    EXPECT_EQ_INT(0, cnt_attempts());
}

TEST(allocation_failure_returns_null)
{
    const char *const parts[] = {"a", "b"};
    cnt_reset();
    cnt_fail_after(0);
    EXPECT_NULL(str_join(parts, 2, ","));
    EXPECT_EQ_INT(0, cnt_live());
}

int main(void)
{
    RUN_TEST(joins_with_separator);
    RUN_TEST(single_part_has_no_separator);
    RUN_TEST(zero_parts_is_an_owned_empty_string);
    RUN_TEST(empty_parts_and_null_separator);
    RUN_TEST(invalid_arguments_allocate_nothing);
    RUN_TEST(allocation_failure_returns_null);
    return UTEST_REPORT();
}
