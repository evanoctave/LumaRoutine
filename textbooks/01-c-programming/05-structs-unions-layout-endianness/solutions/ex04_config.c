#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct config {
    uint8_t node_id;
    uint32_t period_ms;
    bool led_on;
    uint16_t threshold;
};

static bool config_equal(const struct config *a, const struct config *b)
{
    return a->node_id == b->node_id && a->period_ms == b->period_ms &&
           a->led_on == b->led_on && a->threshold == b->threshold;
}

int main(void)
{
    struct config a, b;
    memset(&a, 0x00, sizeof a);
    memset(&b, 0xFF, sizeof b);
    a.node_id = b.node_id = 1;
    a.period_ms = b.period_ms = 500;
    a.led_on = b.led_on = true;
    a.threshold = b.threshold = 80;
    assert(config_equal(&a, &b));
    b.threshold = 81;
    assert(!config_equal(&a, &b));
    printf("ex04 ok\n");
    return 0;
}
