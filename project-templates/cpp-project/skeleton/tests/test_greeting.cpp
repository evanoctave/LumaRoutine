#include "greeting.hpp"
#include "testing.hpp"

TEST(Greeting, UsesTheGivenName) {
    EXPECT_EQ(greeting::greet("Ada"), "Hello, Ada!");
}

TEST(Greeting, EmptyNameGreetsTheWorld) {
    EXPECT_EQ(greeting::greet(""), "Hello, world!");
    EXPECT_TRUE(greeting::greet({}) == "Hello, world!");
}
