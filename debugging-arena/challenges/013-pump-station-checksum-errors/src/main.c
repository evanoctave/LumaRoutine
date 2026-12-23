/* gwsim - host simulation of the pump-station gateway's reporting cycle.
 *
 * Every cycle the gateway queues one sentence per configured channel, the "modem" drains the
 * queue, and the simulated control room checks each sentence the way the real receiver does
 * and writes one log line for it. Bytes outside printable ASCII are shown as \xHH.
 */
#include <stdio.h>

#include "uplink.h"

#define N_CHANNELS 4
#define N_CYCLES   3

typedef struct {
    const char *label;
    const char *unit;
} channel_cfg_t;

/* Channel table of station PS07 as configured on site. */
static const channel_cfg_t k_channels[N_CHANNELS] = {
    { "FLOW",                          "l/s" },
    { "WET_WELL_LEVEL",                "m"   },
    { "PUMP1_CURRENT",                 "A"   },
    { "INLET_PRESSURE_AFTER_STRAINER", "bar" },
};

static const int32_t k_values[N_CYCLES][N_CHANNELS] = {
    { 12500, 2310, 14820, -412 },
    { 12480, 2295, 14790, -398 },
    {     0, 2342,     0,   15 },
};

static void log_rx(const char *s, size_t len)
{
    printf("  rx %-4s ", uplink_sentence_is_valid(s, len) ? "ok" : "BAD");
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\r') {
            printf("\\r");
        } else if (c == '\n') {
            printf("\\n");
        } else if (c >= 0x20u && c < 0x7Fu) {
            putchar(c);
        } else {
            printf("\\x%02X", c);
        }
    }
    putchar('\n');
}

int main(void)
{
    static uplink_t uplink;
    uint32_t        now_ms = 0;

    if (uplink_init(&uplink, "PS07") != UPLINK_OK) {
        fprintf(stderr, "gwsim: bad station id\n");
        return 1;
    }

    for (int cycle = 0; cycle < N_CYCLES; cycle++) {
        printf("cycle %d\n", cycle + 1);
        for (int ch = 0; ch < N_CHANNELS; ch++) {
            uplink_reading_t r;
            r.channel = k_channels[ch].label;
            r.unit = k_channels[ch].unit;
            r.value_milli = k_values[cycle][ch];
            r.quality = (cycle == 2 && ch == 2) ? 'F' : 'A';
            if (uplink_queue_reading(&uplink, &r, now_ms) != UPLINK_OK) {
                printf("  queue rejected %s\n", r.channel);
            }
        }

        size_t      len;
        const char *s;
        while ((s = uplink_peek(&uplink, &len)) != NULL) {
            log_rx(s, len);
            uplink_pop(&uplink);
        }
        printf("  stats: queued=%lu sent=%lu dropped=%lu truncated=%lu\n",
               (unsigned long)uplink.queued, (unsigned long)uplink.sent,
               (unsigned long)uplink.dropped, (unsigned long)uplink.truncated);
        now_ms += 10000u;
    }
    return 0;
}
