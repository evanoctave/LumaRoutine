#include "greeting.h"
#include "utest.h"

TEST(greets_the_given_name) {
    char out[32];
    EXPECT_TRUE(greeting_format(out, sizeof out, "Ada"));
    EXPECT_EQ_STR("Hello, Ada!", out);
}

TEST(missing_name_greets_the_world) {
    char out[32];
    EXPECT_TRUE(greeting_format(out, sizeof out, NULL));
    EXPECT_EQ_STR("Hello, world!", out);
    EXPECT_TRUE(greeting_format(out, sizeof out, ""));
    EXPECT_EQ_STR("Hello, world!", out);
}

TEST(exact_fit_succeeds_and_one_byte_less_truncates) {
    char exact[sizeof "Hello, Ada!"];
    EXPECT_TRUE(greeting_format(exact, sizeof exact, "Ada"));

    char small[sizeof "Hello, Ada!" - 1];
    EXPECT_FALSE(greeting_format(small, sizeof small, "Ada"));
    EXPECT_EQ_STR("Hello, Ada", small);
}

TEST(rejects_a_missing_buffer) {
    char out[1];
    EXPECT_FALSE(greeting_format(NULL, 10, "Ada"));
    EXPECT_FALSE(greeting_format(out, 0, "Ada"));
}

int main(void) {
    RUN_TEST(greets_the_given_name);
    RUN_TEST(missing_name_greets_the_world);
    RUN_TEST(exact_fit_succeeds_and_one_byte_less_truncates);
    RUN_TEST(rejects_a_missing_buffer);
    return UTEST_REPORT();
}
