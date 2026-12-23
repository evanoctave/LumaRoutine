// The one header that tests include. TEST, EXPECT_TRUE and EXPECT_EQ exist with all three
// back ends, so changing TEST_FRAMEWORK does not mean rewriting tests.
#pragma once

#if defined(TESTING_USE_GOOGLETEST)
#include <gtest/gtest.h>
#elif defined(TESTING_USE_CATCH2)
#include <catch2/catch_test_macros.hpp>
#define TEST(suite, name) TEST_CASE(#suite "." #name)
// Catch2 splits the comparison to print both sides, which clang-tidy reads as a mistake.
#define EXPECT_TRUE(condition) CHECK((condition))
#define EXPECT_EQ(left, right) /* NOLINT(bugprone-macro-parentheses) */                            \
    CHECK(left == right)       /* NOLINT(bugprone-chained-comparison,bugprone-macro-parentheses) */
#else
#include "minitest.hpp"
#endif
