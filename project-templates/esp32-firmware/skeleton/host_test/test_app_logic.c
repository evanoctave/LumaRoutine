#include <stdio.h>
#include <stdlib.h>

#include "app_logic.h"

// Unlike assert(), this still runs in a Release build (NDEBUG).
#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);               \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

static void test_rejects_bad_timing(void) {
    heartbeat_t hb;
    CHECK(!heartbeat_init(NULL, 0, 10, 1));
    CHECK(!heartbeat_init(&hb, 0, 0, 0));
    CHECK(!heartbeat_init(&hb, 0, 10, 11));
}

static void test_on_at_start_of_each_period(void) {
    heartbeat_t hb;
    CHECK(heartbeat_init(&hb, 500, 1000, 100));
    CHECK(heartbeat_is_on(&hb, 500));
    CHECK(heartbeat_is_on(&hb, 599));
    CHECK(!heartbeat_is_on(&hb, 600));
    CHECK(!heartbeat_is_on(&hb, 1499));
    CHECK(heartbeat_is_on(&hb, 1500));
    CHECK(!heartbeat_is_on(&hb, 5700)); // several periods skipped, phase kept
}

static void test_survives_counter_wrap(void) {
    heartbeat_t hb;
    const uint32_t start = UINT32_MAX - 49U; // 50 ms before the wrap
    CHECK(heartbeat_init(&hb, start, 1000, 100));
    CHECK(heartbeat_is_on(&hb, UINT32_MAX));
    CHECK(heartbeat_is_on(&hb, 49)); // 99 ms after the start
    CHECK(!heartbeat_is_on(&hb, 50));
    CHECK(heartbeat_is_on(&hb, 950)); // exactly one period after the start
}

int main(void) {
    test_rejects_bad_timing();
    test_on_at_start_of_each_period();
    test_survives_counter_wrap();
    puts("app_logic: all tests passed");
    return 0;
}
