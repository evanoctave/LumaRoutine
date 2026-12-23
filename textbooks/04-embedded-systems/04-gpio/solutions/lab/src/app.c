/* Reference solution of lab task C. */
#include "app.h"

#include "button.h"
#include "pins.h"

#define LD2_PORT 'A'
#define LD2_PIN  5u
#define B1_PORT  'C'
#define B1_PIN   13u

static button_t s_b1;

void app_init(void)
{
    static const pin_desc_t k_pins[] = {
        /* LD2: LED to ground through a resistor, lit when PA5 is high. Slow edges are plenty. */
        { .port = LD2_PORT, .pin = LD2_PIN, .mode = PIN_OUTPUT, .otype = PIN_PUSH_PULL,
          .speed = PIN_SPEED_LOW, .pull = PIN_PULL_NONE, .alternate = 0u, .initial_high = false },
        /* B1: the board already pulls PC13 up; pressing shorts it to ground. */
        { .port = B1_PORT, .pin = B1_PIN, .mode = PIN_INPUT, .otype = PIN_PUSH_PULL,
          .speed = PIN_SPEED_LOW, .pull = PIN_PULL_NONE, .alternate = 0u, .initial_high = false },
    };
    static const button_cfg_t k_b1_cfg = { .active_low = true, .press_ms = 20u, .release_ms = 20u };

    (void)pins_apply(k_pins, sizeof k_pins / sizeof k_pins[0]);   /* constant, known-valid table */
    button_init(&s_b1, &k_b1_cfg);
}

void app_poll(uint32_t now_ms)
{
    if (button_update(&s_b1, pin_get(B1_PORT, B1_PIN), now_ms) == BUTTON_EVENT_PRESSED) {
        pin_toggle(LD2_PORT, LD2_PIN);
    }
}
