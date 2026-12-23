/**
 * @file device_logic.h
 * @brief Sampling schedule, reconnect decisions and message formatting. No hardware, no heap.
 *
 * Times are a free-running millisecond counter that may wrap. Deadlines work across the wrap
 * as long as they are polled more often than every 2^31 ms (about 24.8 days).
 */
#ifndef DEVICE_LOGIC_H
#define DEVICE_LOGIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DEVICE_ID_MAX_LEN 32U
#define TELEMETRY_TOPIC_SIZE 64U
#define TELEMETRY_PAYLOAD_SIZE 96U

typedef struct {
    uint32_t period_ms;
    uint32_t next_due_ms;
} sample_schedule_t;

/** @brief First sample is due at @p now_ms. False if the period is 0 or at least 2^31 ms. */
bool sample_schedule_init(sample_schedule_t *schedule, uint32_t now_ms, uint32_t period_ms);

/** @brief True at most once per period. Missed periods are skipped, not replayed. */
bool sample_schedule_poll(sample_schedule_t *schedule, uint32_t now_ms);

/** @brief @p base_ms doubled @p attempt times, never more than @p max_ms. */
uint32_t backoff_delay_ms(uint32_t attempt, uint32_t base_ms, uint32_t max_ms);

typedef enum {
    LINK_EVENT_WIFI_UP, /**< An IP address was obtained. */
    LINK_EVENT_WIFI_DOWN,
    LINK_EVENT_MQTT_UP,
    LINK_EVENT_MQTT_DOWN
} link_event_t;

/** Connection state. Wi-Fi and MQTT are tracked separately because their events can cross. */
typedef struct {
    bool wifi_up;
    bool mqtt_up;
    bool retry_pending;
    uint32_t attempts; /**< Failures since Wi-Fi was last up. */
    uint32_t retry_at_ms;
    uint32_t base_ms;
    uint32_t max_ms; /**< Must be below 2^31. */
} link_t;

void link_init(link_t *link, uint32_t base_ms, uint32_t max_ms);

/** @brief Apply one event. A Wi-Fi loss schedules a retry with exponential backoff. */
void link_handle(link_t *link, link_event_t event, uint32_t now_ms);

/** @brief True once when a scheduled Wi-Fi reconnect attempt is due. */
bool link_take_retry(link_t *link, uint32_t now_ms);

bool link_can_publish(const link_t *link);

typedef struct {
    uint32_t seq;
    uint32_t uptime_ms;
    uint32_t free_heap_bytes;
} telemetry_t;

/** @brief 1 to DEVICE_ID_MAX_LEN characters from A-Z a-z 0-9 '-' '_' (no MQTT wildcards). */
bool device_id_is_valid(const char *device_id);

/** @return length written, or -1 if the identifier is invalid or @p size is too small. */
int telemetry_topic(char *buf, size_t size, const char *device_id);

/** @return length of the JSON written, or -1 if @p size is too small. */
int telemetry_payload(char *buf, size_t size, const telemetry_t *sample);

#endif
