#include "chardev_logic.h"

#include "utest.h"

UTEST(clamp_size, zero_selects_the_default) {
    ASSERT_EQ(CHARDEV_SIZE_DEFAULT, chardev_clamp_size(0));
}

UTEST(clamp_size, values_are_limited_to_the_range) {
    ASSERT_EQ(CHARDEV_SIZE_MIN, chardev_clamp_size(1));
    ASSERT_EQ(CHARDEV_SIZE_MIN, chardev_clamp_size(CHARDEV_SIZE_MIN));
    ASSERT_EQ(100u, chardev_clamp_size(100));
    ASSERT_EQ(CHARDEV_SIZE_MAX, chardev_clamp_size(CHARDEV_SIZE_MAX));
    ASSERT_EQ(CHARDEV_SIZE_MAX, chardev_clamp_size(CHARDEV_SIZE_MAX + 1u));
    ASSERT_EQ(CHARDEV_SIZE_MAX, chardev_clamp_size(~0u));
}

UTEST_MAIN()
