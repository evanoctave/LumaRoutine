/* The real backend, pointed at ordinary files. This checks paths and formats, not hardware. */
#include "board_linux.h"
#include "utest.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool write_text(const char *path, const char *text) {
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }
    bool ok = fputs(text, file) >= 0;
    return fclose(file) == 0 && ok;
}

static const char *read_text(const char *path, char *out, size_t size) {
    memset(out, 0, size);
    FILE *file = fopen(path, "r");
    if (file != NULL) {
        size_t got = fread(out, 1, size - 1, file);
        out[got] = '\0';
        (void)fclose(file);
    }
    return out;
}

TEST(writes_max_brightness_then_zero) {
    (void)mkdir("fake-leds", 0755); /* may exist from an earlier run */
    (void)mkdir("fake-leds/led0", 0755);
    ASSERT_TRUE(write_text("fake-leds/led0/brightness", "0\n"));
    ASSERT_TRUE(write_text("fake-leds/led0/max_brightness", "255\n"));

    struct board_linux hardware;
    struct board board;
    ASSERT_TRUE(board_linux_init(&hardware, &board, "fake-leds", "led0") == 0);
    char text[16];
    EXPECT_EQ_INT(0, board.led_set(board.ctx, true));
    EXPECT_EQ_STR("255\n", read_text(hardware.brightness_path, text, sizeof text));
    EXPECT_EQ_INT(0, board.led_set(board.ctx, false));
    EXPECT_EQ_STR("0\n", read_text(hardware.brightness_path, text, sizeof text));
}

TEST(reports_a_missing_led_and_refuses_paths) {
    struct board_linux hardware;
    struct board board;
    EXPECT_EQ_INT(-ENOENT, board_linux_init(&hardware, &board, "fake-leds", "absent"));
    EXPECT_EQ_INT(-EINVAL, board_linux_init(&hardware, &board, "fake-leds", "../led0"));
    EXPECT_EQ_INT(-EINVAL, board_linux_init(&hardware, &board, "fake-leds", ".."));
    EXPECT_EQ_INT(-EINVAL, board_linux_init(&hardware, &board, "fake-leds", ""));
}

int main(void) {
    RUN_TEST(writes_max_brightness_then_zero);
    RUN_TEST(reports_a_missing_led_and_refuses_paths);
    return UTEST_REPORT();
}
