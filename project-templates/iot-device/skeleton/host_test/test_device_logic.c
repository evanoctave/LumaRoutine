#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device_logic.h"

// Unlike assert(), this still runs in a Release build (NDEBUG).
#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);               \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

// Each CHECK counts as a branch, which says nothing about how hard a test is to read.
// NOLINTBEGIN(readability-function-cognitive-complexity)
static void test_schedule(void) {
    sample_schedule_t s;
    CHECK(!sample_schedule_init(&s, 0, 0));
    CHECK(sample_schedule_init(&s, UINT32_MAX - 9U, 100)); // crosses the counter wrap
    CHECK(sample_schedule_poll(&s, UINT32_MAX - 9U));
    CHECK(!sample_schedule_poll(&s, UINT32_MAX));
    CHECK(!sample_schedule_poll(&s, 89));
    CHECK(sample_schedule_poll(&s, 90));
    CHECK(sample_schedule_poll(&s, 450)); // several periods late: one sample only
    CHECK(!sample_schedule_poll(&s, 450));
    CHECK(sample_schedule_poll(&s, 490)); // and still on the original grid
}

static void test_backoff(void) {
    CHECK(backoff_delay_ms(0, 1000, 60000) == 1000);
    CHECK(backoff_delay_ms(3, 1000, 60000) == 8000);
    CHECK(backoff_delay_ms(6, 1000, 60000) == 60000);
    CHECK(backoff_delay_ms(UINT32_MAX, 1000, 60000) == 60000);
    CHECK(backoff_delay_ms(40, 1, UINT32_MAX) == UINT32_MAX);
    CHECK(backoff_delay_ms(5, 0, 60000) == 0);
}

static void test_link_retries_with_backoff(void) {
    link_t link;
    link_init(&link, 1000, 60000);
    CHECK(!link_take_retry(&link, 0));
    link_handle(&link, LINK_EVENT_WIFI_DOWN, 0);
    CHECK(!link_take_retry(&link, 999));
    CHECK(link_take_retry(&link, 1000));
    CHECK(!link_take_retry(&link, 1000)); // only once per failure
    link_handle(&link, LINK_EVENT_WIFI_DOWN, 1500);
    CHECK(!link_take_retry(&link, 3499));
    CHECK(link_take_retry(&link, 3500));
    link_handle(&link, LINK_EVENT_WIFI_UP, 4000);
    link_handle(&link, LINK_EVENT_WIFI_DOWN, 5000);
    CHECK(link_take_retry(&link, 6000)); // success reset the delay
}

static void test_link_publish_gate(void) {
    link_t link;
    link_init(&link, 1000, 60000);
    link_handle(&link, LINK_EVENT_WIFI_UP, 0);
    CHECK(!link_can_publish(&link));
    link_handle(&link, LINK_EVENT_MQTT_UP, 0);
    CHECK(link_can_publish(&link));
    // A short Wi-Fi drop that the MQTT client never notices must not leave us stuck.
    link_handle(&link, LINK_EVENT_WIFI_DOWN, 10);
    CHECK(!link_can_publish(&link));
    link_handle(&link, LINK_EVENT_WIFI_UP, 20);
    CHECK(link_can_publish(&link));
    link_handle(&link, LINK_EVENT_MQTT_DOWN, 30);
    CHECK(!link_can_publish(&link));
}

static void test_formatting(void) {
    char buf[TELEMETRY_PAYLOAD_SIZE];
    const telemetry_t sample = {.seq = 7, .uptime_ms = 1234, .free_heap_bytes = 4096};
    const char *expected = "{\"seq\":7,\"uptime_ms\":1234,\"free_heap_bytes\":4096}";

    CHECK(telemetry_payload(buf, sizeof buf, &sample) == (int)strlen(expected));
    CHECK(strcmp(buf, expected) == 0);
    CHECK(telemetry_payload(buf, strlen(expected), &sample) == -1); // no room for the NUL

    const telemetry_t largest = {UINT32_MAX, UINT32_MAX, UINT32_MAX};
    CHECK(telemetry_payload(buf, sizeof buf, &largest) > 0);

    CHECK(telemetry_topic(buf, sizeof buf, "bench-1") > 0);
    CHECK(strcmp(buf, "devices/bench-1/telemetry") == 0);
    CHECK(telemetry_topic(buf, sizeof buf, "") == -1);
    CHECK(telemetry_topic(buf, sizeof buf, "a/b") == -1);
    CHECK(telemetry_topic(buf, sizeof buf, "#") == -1);
    CHECK(device_id_is_valid("abcdefghijklmnopqrstuvwxyz012345"));   // 32
    CHECK(!device_id_is_valid("abcdefghijklmnopqrstuvwxyz0123456")); // 33
}

// NOLINTEND(readability-function-cognitive-complexity)

int main(void) {
    test_schedule();
    test_backoff();
    test_link_retries_with_backoff();
    test_link_publish_gate();
    test_formatting();
    puts("device_logic: all tests passed");
    return 0;
}
