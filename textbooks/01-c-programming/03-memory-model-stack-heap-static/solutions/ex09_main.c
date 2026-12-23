/*
 * ex09_main.c - tests for the exercise 9 solution. Because the state is reachable only
 * through the interface, each test can start from a known state with status_reset().
 */
#include <stdio.h>
#include <string.h>

#include "ex09_status.h"

static int failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            printf("  FAIL line %d: %s\n", __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

int main(void)
{
    char text[STATUS_MSG_MAX];
    char small[5];
    int i;

    status_reset();
    CHECK(status_uptime_ms() == 0);
    CHECK(status_level() == STATUS_OK);
    CHECK(status_message(text, sizeof text) == 0 && text[0] == '\0');

    for (i = 0; i < 250; i++) {
        status_tick();
    }
    CHECK(status_uptime_ms() == 250);

    CHECK(status_report(STATUS_WARN, "bus voltage low"));
    CHECK(status_level() == STATUS_WARN);
    CHECK(status_report(STATUS_FAULT, "overtemperature"));
    CHECK(status_report(STATUS_WARN, "bus voltage low again")); /* must not hide the fault */
    CHECK(status_level() == STATUS_FAULT);
    CHECK(status_message(text, sizeof text) == 15 && strcmp(text, "overtemperature") == 0);

    CHECK(status_message(small, sizeof small) == 4 && strcmp(small, "over") == 0);
    CHECK(status_message(NULL, 8) == 0);
    CHECK(!status_report(STATUS_WARN, NULL));
    CHECK(!status_report((status_level_t)7, "invalid level"));
    CHECK(status_level() == STATUS_FAULT);

    /* the caller's copy is independent of the module's buffer */
    status_reset();
    CHECK(strcmp(text, "overtemperature") == 0);
    CHECK(status_level() == STATUS_OK && status_uptime_ms() == 0);

    CHECK(status_report(STATUS_WARN, "0123456789012345678901234567890123456789"));
    CHECK(status_message(text, sizeof text) == STATUS_MSG_MAX - 1u);

    printf("%s\n", failures == 0 ? "ex09: PASS" : "ex09: FAIL");
    return failures == 0 ? 0 : 1;
}
