// Hardware and RTOS glue only. Anything worth testing belongs in components/app_logic.
#include <inttypes.h>
#include <stdbool.h>

#include "app_logic.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "{{project_slug}}";

void app_main(void) {
    heartbeat_t heartbeat;
    bool was_on = false;

    ESP_LOGI(TAG, "hello from {{project_slug}}");
    if (!heartbeat_init(&heartbeat, 0, 1000, 100)) {
        ESP_LOGE(TAG, "bad heartbeat timing");
        return;
    }
    for (;;) {
        uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        bool on = heartbeat_is_on(&heartbeat, now_ms);
        if (on != was_on) {
            // Printed instead of driving a pin: which pin has the LED depends on your board.
            ESP_LOGI(TAG, "heartbeat %s at %" PRIu32 " ms", on ? "on" : "off", now_ms);
            was_on = on;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
