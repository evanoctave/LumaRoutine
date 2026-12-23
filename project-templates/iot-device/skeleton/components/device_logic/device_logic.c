#include "device_logic.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

// Wrap-safe "now >= deadline": the difference is in the lower half of the range once passed.
static bool reached(uint32_t now_ms, uint32_t deadline_ms) {
    return now_ms - deadline_ms < UINT32_C(0x80000000);
}

bool sample_schedule_init(sample_schedule_t *schedule, uint32_t now_ms, uint32_t period_ms) {
    if (schedule == NULL || period_ms == 0 || period_ms >= UINT32_C(0x80000000)) {
        return false;
    }
    schedule->period_ms = period_ms;
    schedule->next_due_ms = now_ms;
    return true;
}

bool sample_schedule_poll(sample_schedule_t *schedule, uint32_t now_ms) {
    if (!reached(now_ms, schedule->next_due_ms)) {
        return false;
    }
    // Stay on the original grid so that late polls do not accumulate as drift.
    uint32_t late = now_ms - schedule->next_due_ms;
    schedule->next_due_ms += late - (late % schedule->period_ms) + schedule->period_ms;
    return true;
}

uint32_t backoff_delay_ms(uint32_t attempt, uint32_t base_ms, uint32_t max_ms) {
    uint32_t delay = base_ms < max_ms ? base_ms : max_ms;
    for (uint32_t i = 0; i < attempt && delay > 0 && delay < max_ms; i++) {
        delay = delay > max_ms / 2 ? max_ms : delay * 2; // cannot overflow
    }
    return delay;
}

void link_init(link_t *link, uint32_t base_ms, uint32_t max_ms) {
    *link = (link_t){.base_ms = base_ms, .max_ms = max_ms};
}

void link_handle(link_t *link, link_event_t event, uint32_t now_ms) {
    switch (event) {
    case LINK_EVENT_WIFI_UP:
        link->wifi_up = true;
        link->retry_pending = false;
        link->attempts = 0;
        break;
    case LINK_EVENT_WIFI_DOWN:
        link->wifi_up = false;
        link->retry_pending = true;
        link->retry_at_ms = now_ms + backoff_delay_ms(link->attempts, link->base_ms, link->max_ms);
        if (link->attempts < UINT32_MAX) {
            link->attempts++;
        }
        break;
    case LINK_EVENT_MQTT_UP:
        link->mqtt_up = true;
        break;
    case LINK_EVENT_MQTT_DOWN:
        link->mqtt_up = false;
        break;
    }
}

bool link_take_retry(link_t *link, uint32_t now_ms) {
    if (!link->retry_pending || !reached(now_ms, link->retry_at_ms)) {
        return false;
    }
    link->retry_pending = false;
    return true;
}

bool link_can_publish(const link_t *link) {
    return link->wifi_up && link->mqtt_up;
}

bool device_id_is_valid(const char *device_id) {
    static const char allowed[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    if (device_id == NULL) {
        return false;
    }
    size_t len = strlen(device_id);
    return len > 0 && len <= DEVICE_ID_MAX_LEN && strspn(device_id, allowed) == len;
}

// snprintf returns the length it wanted to write; treat truncation as an error.
static int checked_length(int written, size_t size) {
    return written >= 0 && (size_t)written < size ? written : -1;
}

int telemetry_topic(char *buf, size_t size, const char *device_id) {
    if (!device_id_is_valid(device_id)) {
        return -1;
    }
    return checked_length(snprintf(buf, size, "devices/%s/telemetry", device_id), size);
}

int telemetry_payload(char *buf, size_t size, const telemetry_t *sample) {
    int written =
        snprintf(buf, size,
                 "{\"seq\":%" PRIu32 ",\"uptime_ms\":%" PRIu32 ",\"free_heap_bytes\":%" PRIu32 "}",
                 sample->seq, sample->uptime_ms, sample->free_heap_bytes);
    return checked_length(written, size);
}
