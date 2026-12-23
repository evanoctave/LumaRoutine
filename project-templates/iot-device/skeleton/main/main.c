// Wi-Fi and MQTT glue. Decisions (when to sample, when to retry, what to send) are made in
// components/device_logic. Event handlers only post to a queue, so that the link state has a
// single owner (the app_main task) and needs no lock.
#include <inttypes.h>
#include <string.h>

#include "device_logic.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "nvs_flash.h"

#define RETRY_BASE_MS 1000U
#define RETRY_MAX_MS 60000U

static const char *TAG = "{{project_slug}}";
static QueueHandle_t s_events;

static uint32_t now_ms(void) {
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static void post(link_event_t event) {
    if (xQueueSend(s_events, &event, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGE(TAG, "event queue full, event %d lost", (int)event);
    }
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)data;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (esp_wifi_connect() != ESP_OK) {
            post(LINK_EVENT_WIFI_DOWN);
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        post(LINK_EVENT_WIFI_DOWN);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        post(LINK_EVENT_WIFI_UP);
    }
}

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)base;
    (void)data;
    if (id == MQTT_EVENT_CONNECTED) {
        post(LINK_EVENT_MQTT_UP);
    } else if (id == MQTT_EVENT_DISCONNECTED) {
        post(LINK_EVENT_MQTT_DOWN);
    }
}

// The SSID and password fields are fixed-size and need no terminator when completely full.
static void copy_field(uint8_t *dst, size_t size, const char *src) {
    size_t len = strlen(src);
    memcpy(dst, src, len < size ? len : size);
}

static void wifi_start(void) {
    esp_err_t err = nvs_flash_init(); // the Wi-Fi driver keeps calibration data in NVS
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event,
                                                        NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                        on_wifi_event, NULL, NULL));

    wifi_config_t config = {0};
    copy_field(config.sta.ssid, sizeof config.sta.ssid, CONFIG_DEVICE_WIFI_SSID);
    copy_field(config.sta.password, sizeof config.sta.password, CONFIG_DEVICE_WIFI_PASSWORD);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

// The client reconnects to the broker by itself once started.
static esp_mqtt_client_handle_t mqtt_start(void) {
    const esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_DEVICE_MQTT_URI,
        .credentials.client_id = CONFIG_DEVICE_ID,
        .credentials.username =
            CONFIG_DEVICE_MQTT_USERNAME[0] != '\0' ? CONFIG_DEVICE_MQTT_USERNAME : NULL,
        .credentials.authentication.password =
            CONFIG_DEVICE_MQTT_PASSWORD[0] != '\0' ? CONFIG_DEVICE_MQTT_PASSWORD : NULL,
    };
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "cannot create the MQTT client; check the broker URI");
        return NULL;
    }
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
    return client;
}

void app_main(void) {
    static char topic[TELEMETRY_TOPIC_SIZE];
    static char payload[TELEMETRY_PAYLOAD_SIZE];
    esp_mqtt_client_handle_t client = NULL;
    sample_schedule_t schedule;
    link_t link;
    uint32_t seq = 0;

    if (telemetry_topic(topic, sizeof topic, CONFIG_DEVICE_ID) < 0) {
        ESP_LOGE(TAG, "invalid device identifier; run idf.py menuconfig");
        return;
    }
    if (strcmp(CONFIG_DEVICE_WIFI_SSID, "CHANGE_ME_SSID") == 0) {
        ESP_LOGE(TAG, "Wi-Fi is still the placeholder; run idf.py menuconfig");
    }
    s_events = xQueueCreate(16, sizeof(link_event_t));
    if (s_events == NULL ||
        !sample_schedule_init(&schedule, now_ms(), CONFIG_DEVICE_SAMPLE_PERIOD_MS)) {
        ESP_LOGE(TAG, "initialisation failed");
        return;
    }
    link_init(&link, RETRY_BASE_MS, RETRY_MAX_MS);
    wifi_start();

    for (;;) {
        link_event_t event;
        if (xQueueReceive(s_events, &event, pdMS_TO_TICKS(100)) == pdTRUE) {
            link_handle(&link, event, now_ms());
            if (event == LINK_EVENT_WIFI_UP && client == NULL) {
                client = mqtt_start();
            }
        }
        uint32_t now = now_ms();
        if (link_take_retry(&link, now) && esp_wifi_connect() != ESP_OK) {
            link_handle(&link, LINK_EVENT_WIFI_DOWN, now); // schedule the next attempt
        }
        if (!sample_schedule_poll(&schedule, now)) {
            continue;
        }
        const telemetry_t sample = {
            .seq = seq++,
            .uptime_ms = now,
            .free_heap_bytes = esp_get_free_heap_size(), // stands in for a real sensor
        };
        if (!link_can_publish(&link) || client == NULL) {
            // Dropped, not buffered. The gap in "seq" shows the receiver what is missing.
            ESP_LOGW(TAG, "offline, sample %" PRIu32 " dropped", sample.seq);
        } else if (telemetry_payload(payload, sizeof payload, &sample) < 0 ||
                   esp_mqtt_client_publish(client, topic, payload, 0, 1, 0) < 0) {
            ESP_LOGW(TAG, "publish of sample %" PRIu32 " failed", sample.seq);
        }
    }
}
