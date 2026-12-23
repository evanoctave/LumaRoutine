#include "blink.h"
#include "board_mock.h"
#include "utest.h"

#include <errno.h>

TEST(each_blink_is_on_wait_off_wait) {
    struct board_mock mock;
    struct board board = board_mock_init(&mock);
    EXPECT_EQ_INT(0, blink_run(&board, 2, 250));
    EXPECT_EQ_STR("1d0d1d0d", mock.log);
    EXPECT_EQ_INT(1000, mock.delayed_ms);
}

TEST(zero_count_does_nothing) {
    struct board_mock mock;
    struct board board = board_mock_init(&mock);
    EXPECT_EQ_INT(0, blink_run(&board, 0, 250));
    EXPECT_EQ_STR("", mock.log);
}

TEST(a_failed_write_stops_and_tries_to_switch_off) {
    struct board_mock mock;
    struct board board = board_mock_init(&mock);
    mock.fail_on_set = 2; /* the first "off" */
    EXPECT_EQ_INT(-EIO, blink_run(&board, 5, 10));
    EXPECT_EQ_STR("1d00", mock.log);
}

TEST(rejects_an_incomplete_board) {
    struct board board = {0};
    EXPECT_EQ_INT(-EINVAL, blink_run(&board, 1, 1));
    EXPECT_EQ_INT(-EINVAL, blink_run(NULL, 1, 1));
}

int main(void) {
    RUN_TEST(each_blink_is_on_wait_off_wait);
    RUN_TEST(zero_count_does_nothing);
    RUN_TEST(a_failed_write_stops_and_tries_to_switch_off);
    RUN_TEST(rejects_an_incomplete_board);
    return UTEST_REPORT();
}
