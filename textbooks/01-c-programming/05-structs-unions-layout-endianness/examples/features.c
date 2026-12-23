/* Flexible array members, designated initializers, compound literals, struct
 * assignment, and why memcmp is not struct equality. Uses malloc: host demo. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct packet {
    uint16_t len;
    uint8_t type;
    uint8_t data[]; /* flexible array member: must be last */
};

struct uart_config {
    uint32_t baud;
    uint8_t data_bits;
    uint8_t stop_bits;
    bool parity;
};

struct sample {
    uint8_t channel; /* 3 padding bytes follow */
    uint32_t value;
};

static struct packet *packet_new(uint8_t type, const void *payload, uint16_t len)
{
    struct packet *p = malloc(sizeof *p + len);
    if (p == NULL) {
        return NULL;
    }
    p->len = len;
    p->type = type;
    if (len != 0) {
        memcpy(p->data, payload, len);
    }
    return p;
}

static void uart_print(const struct uart_config *c)
{
    printf("uart %u baud, %u data, %u stop, parity %d\n", (unsigned)c->baud,
           (unsigned)c->data_bits, (unsigned)c->stop_bits, c->parity);
}

static bool sample_equal(const struct sample *a, const struct sample *b)
{
    return a->channel == b->channel && a->value == b->value;
}

int main(void)
{
    printf("sizeof(struct packet) = %zu, offsetof data = %zu\n", sizeof(struct packet),
           offsetof(struct packet, data));
    struct packet *p = packet_new(7, "hello", 5);
    if (p == NULL) {
        return 1;
    }
    printf("packet type %u len %u payload %.*s\n", (unsigned)p->type, (unsigned)p->len,
           (int)p->len, (const char *)p->data);
    free(p);

    /* Designated initializer: unnamed members become zero. */
    struct uart_config cfg = {.baud = 115200, .data_bits = 8, .stop_bits = 1};
    struct uart_config copy = cfg; /* assignment copies every member */
    copy.baud = 9600;
    uart_print(&cfg);
    uart_print(&copy);

    /* Compound literal: an unnamed object, here passed by address. */
    uart_print(&(struct uart_config){.baud = 57600, .data_bits = 7, .parity = true});

    struct sample a, b;
    memset(&a, 0x00, sizeof a); /* stand-in for "whatever was on the stack" */
    memset(&b, 0xAA, sizeof b);
    a.channel = b.channel = 3;
    a.value = b.value = 1000;
    printf("members equal: %d, memcmp equal: %d\n", sample_equal(&a, &b),
           memcmp(&a, &b, sizeof a) == 0);
    return 0;
}
