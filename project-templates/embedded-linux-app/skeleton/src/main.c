/* Command line handling and wiring only: logic belongs in blink.c, hardware in board_linux.c. */
#include "blink.h"
#include "board_linux.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void usage(FILE *out, const char *program) {
    (void)fprintf(out,
                  "usage: %s -l LED [-n COUNT] [-p HALF_PERIOD_MS] [-d LEDS_DIR]\n"
                  "  -l LED   name of a directory in LEDS_DIR (default /sys/class/leds)\n",
                  program);
}

static bool parse_number(const char *text, unsigned max, unsigned *out) {
    if (text[0] < '0' || text[0] > '9') {
        return false; /* strtoul would silently accept a minus sign */
    }
    char *end = NULL;
    errno = 0;
    unsigned long value = strtoul(text, &end, 10);
    if (errno != 0 || *end != '\0' || value > max) {
        return false;
    }
    *out = (unsigned)value;
    return true;
}

int main(int argc, char **argv) {
    const char *leds_dir = "/sys/class/leds";
    const char *led_name = NULL;
    unsigned count = 3;
    unsigned half_period_ms = 500;

    int option;
    while ((option = getopt(argc, argv, "l:n:p:d:h")) != -1) {
        bool ok = true;
        switch (option) {
        case 'l':
            led_name = optarg;
            break;
        case 'n':
            ok = parse_number(optarg, 1000000U, &count);
            break;
        case 'p':
            ok = parse_number(optarg, 60000U, &half_period_ms);
            break;
        case 'd':
            leds_dir = optarg;
            break;
        case 'h':
            usage(stdout, argv[0]);
            return 0;
        default:
            ok = false;
            break;
        }
        if (!ok) {
            usage(stderr, argv[0]);
            return 2;
        }
    }
    if (led_name == NULL || optind != argc) {
        usage(stderr, argv[0]);
        return 2;
    }

    struct board_linux hardware;
    struct board board;
    int err = board_linux_init(&hardware, &board, leds_dir, led_name);
    if (err == 0) {
        err = blink_run(&board, count, half_period_ms);
    }
    if (err != 0) {
        (void)fprintf(stderr, "LED '%s' in %s: %s\n", led_name, leds_dir, strerror(-err));
        return 1;
    }
    (void)printf("blinked %u times on %s\n", count, hardware.brightness_path);
    return 0;
}
