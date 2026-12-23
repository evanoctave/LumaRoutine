#include <stdint.h>
#include <string.h>

#include "eos/compiler.h"
#include "eos/status.h"
#include "utest.h"

TEST(ok_is_zero_and_errors_are_negative)
{
    EXPECT_EQ_INT(0, EOS_OK);
#define CHECK_NEGATIVE(name, value, text) \
    if ((value) != 0) { EXPECT_TRUE((value) < 0); }
    EOS_STATUS_TABLE(CHECK_NEGATIVE)
#undef CHECK_NEGATIVE
}

TEST(every_code_has_text_and_name)
{
#define CHECK_TEXT(name, value, text)                       \
    EXPECT_EQ_STR(text, eos_status_str(name));              \
    EXPECT_EQ_STR(#name, eos_status_name(name));
    EOS_STATUS_TABLE(CHECK_TEXT)
#undef CHECK_TEXT
}

TEST(unknown_code_is_handled)
{
    EXPECT_EQ_STR("unknown status", eos_status_str((eos_status_t)-9999));
    EXPECT_EQ_STR("EOS_?", eos_status_name((eos_status_t)12345));
}

TEST(codes_are_unique)
{
    static const int codes[] = {
#define LIST(name, value, text) (value),
        EOS_STATUS_TABLE(LIST)
#undef LIST
    };
    for (size_t i = 0; i < EOS_ARRAY_LEN(codes); i++) {
        for (size_t j = i + 1; j < EOS_ARRAY_LEN(codes); j++) {
            EXPECT_TRUE(codes[i] != codes[j]);
        }
    }
}

struct outer {
    int a;
    double b;
    char c;
};

TEST(helper_macros)
{
    int arr[7];
    EXPECT_EQ_UINT(7u, EOS_ARRAY_LEN(arr));
    EXPECT_EQ_INT(3, EOS_MIN(3, 9));
    EXPECT_EQ_INT(9, EOS_MAX(3, 9));
    EXPECT_TRUE(EOS_IS_POW2(64u));
    EXPECT_FALSE(EOS_IS_POW2(0u));
    EXPECT_FALSE(EOS_IS_POW2(48u));
    EXPECT_EQ_UINT(16u, EOS_ALIGN_UP(9u, 8u));
    EXPECT_EQ_UINT(8u, EOS_ALIGN_UP(8u, 8u));

    struct outer o = {1, 2.0, 'x'};
    char *pc = &o.c;
    EXPECT_EQ_PTR(&o, EOS_CONTAINER_OF(pc, struct outer, c));
    EOS_UNUSED(arr);
}

int main(void)
{
    RUN_TEST(ok_is_zero_and_errors_are_negative);
    RUN_TEST(every_code_has_text_and_name);
    RUN_TEST(unknown_code_is_handled);
    RUN_TEST(codes_are_unique);
    RUN_TEST(helper_macros);
    return UTEST_REPORT();
}
