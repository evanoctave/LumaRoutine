/* Tagged unions, and two ways to look at the bits of a float. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum event_kind { EVENT_BUTTON, EVENT_ADC, EVENT_FAULT };

struct event {
    enum event_kind kind; /* the tag says which union member is live */
    union {
        struct {
            uint8_t pin;
            bool pressed;
        } button;
        struct {
            uint8_t channel;
            uint16_t raw;
        } adc;
        struct {
            uint32_t code;
        } fault;
    } as;
};

static void event_print(const struct event *e)
{
    switch (e->kind) { /* no default: -Wswitch reports a forgotten kind */
    case EVENT_BUTTON:
        printf("button pin %u %s\n", (unsigned)e->as.button.pin,
               e->as.button.pressed ? "down" : "up");
        return;
    case EVENT_ADC:
        printf("adc ch %u raw %u\n", (unsigned)e->as.adc.channel, (unsigned)e->as.adc.raw);
        return;
    case EVENT_FAULT:
        printf("fault code 0x%08x\n", (unsigned)e->as.fault.code);
        return;
    }
    printf("corrupt tag %d\n", (int)e->kind);
}

static uint32_t bits_by_union(float f)
{
    union {
        float f;
        uint32_t u;
    } pun = {.f = f};
    return pun.u; /* allowed in C; undefined in C++ */
}

static uint32_t bits_by_memcpy(float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u); /* allowed in both languages */
    return u;
}

_Static_assert(sizeof(float) == sizeof(uint32_t), "needs a 32-bit float");

int main(void)
{
    const struct event queue[] = {
        {.kind = EVENT_BUTTON, .as.button = {.pin = 13, .pressed = true}},
        {.kind = EVENT_ADC, .as.adc = {.channel = 2, .raw = 3021}},
        {.kind = EVENT_FAULT, .as.fault = {.code = 0xDEAD0001u}},
    };
    for (size_t i = 0; i < sizeof queue / sizeof queue[0]; i++) {
        event_print(&queue[i]);
    }
    printf("sizeof(struct event) = %zu, largest member = %zu\n", sizeof(struct event),
           sizeof queue[0].as);
    printf("1.0f  union 0x%08x  memcpy 0x%08x\n", (unsigned)bits_by_union(1.0f),
           (unsigned)bits_by_memcpy(1.0f));
    printf("-2.5f union 0x%08x  memcpy 0x%08x\n", (unsigned)bits_by_union(-2.5f),
           (unsigned)bits_by_memcpy(-2.5f));
    return 0;
}
