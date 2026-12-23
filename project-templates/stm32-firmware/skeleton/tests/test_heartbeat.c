#include <stdio.h>

#include "heartbeat.h"

static int failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            (void)printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                           \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

int main(void) { // NOLINT(readability-function-cognitive-complexity)
    heartbeat_t hb;

    heartbeat_init(&hb, 500u, 1000u);
    CHECK(!hb.led_on);
    CHECK(!heartbeat_poll(&hb, 1499u));
    CHECK(heartbeat_poll(&hb, 1500u) && hb.led_on);
    CHECK(!heartbeat_poll(&hb, 1500u));
    CHECK(heartbeat_poll(&hb, 2000u) && !hb.led_on);

    /* The counter wraps between the start and the deadline. */
    heartbeat_init(&hb, 500u, UINT32_MAX - 99u);
    CHECK(!heartbeat_poll(&hb, UINT32_MAX));
    CHECK(!heartbeat_poll(&hb, 399u));
    CHECK(heartbeat_poll(&hb, 400u));

    (void)printf("test_heartbeat: %s\n", failures == 0 ? "ok" : "FAILED");
    return failures == 0 ? 0 : 1;
}
