#include "board_linux.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* errno can be 0 after some stdio failures; never report that as success. */
static int last_error(void) {
    return errno != 0 ? -errno : -EIO;
}

static int led_set(void *ctx, bool on) {
    const struct board_linux *self = ctx;
    FILE *file = fopen(self->brightness_path, "w");
    if (file == NULL) {
        return last_error();
    }
    int err = 0;
    if (fprintf(file, "%u\n", on ? self->on_value : 0U) < 0) {
        err = last_error();
    }
    /* A sysfs store error usually appears only when the buffer is flushed here. */
    if (fclose(file) != 0 && err == 0) {
        err = last_error();
    }
    return err;
}

static void delay_ms(void *ctx, unsigned ms) {
    (void)ctx;
    struct timespec left = {.tv_sec = (time_t)(ms / 1000U),
                            .tv_nsec = (long)(ms % 1000U) * 1000000L};
    while (nanosleep(&left, &left) != 0 && errno == EINTR) {
    }
}

static unsigned read_on_value(const char *leds_dir, const char *led_name) {
    char path[512];
    unsigned value = 1;
    int n = snprintf(path, sizeof path, "%s/%s/max_brightness", leds_dir, led_name);
    if (n < 0 || (size_t)n >= sizeof path) {
        return value;
    }
    FILE *file = fopen(path, "r");
    if (file != NULL) {
        char text[32];
        if (fgets(text, sizeof text, file) != NULL) {
            unsigned long parsed = strtoul(text, NULL, 10); /* 0 when there is no number */
            if (parsed > 0 && parsed <= UINT_MAX) {
                value = (unsigned)parsed;
            }
        }
        (void)fclose(file);
    }
    return value;
}

int board_linux_init(struct board_linux *self, struct board *board, const char *leds_dir,
                     const char *led_name) {
    if (led_name[0] == '\0' || strchr(led_name, '/') != NULL || strcmp(led_name, ".") == 0 ||
        strcmp(led_name, "..") == 0) {
        return -EINVAL;
    }
    int n = snprintf(self->brightness_path, sizeof self->brightness_path, "%s/%s/brightness",
                     leds_dir, led_name);
    if (n < 0 || (size_t)n >= sizeof self->brightness_path) {
        return -ENAMETOOLONG;
    }
    if (access(self->brightness_path, W_OK) != 0) {
        return last_error();
    }
    self->on_value = read_on_value(leds_dir, led_name);
    *board = (struct board){.led_set = led_set, .delay_ms = delay_ms, .ctx = self};
    return 0;
}
