/**
 * @file replay.c
 * @brief Replays ten minutes of plant traffic against the broker, one publish round per
 *        second, and prints the gateway's heap counters once a minute. READ-ONLY.
 *
 * After four minutes the line-1 overview dashboard is connected; after eight it is restarted.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "broker.h"
#include "memtrack.h"

static unsigned long delivered[BROKER_MAX_CLIENTS];

static send_status_t count_send(void *ctx, const char *topic, const void *payload, size_t len)
{
    (void)topic;
    (void)payload;
    (void)len;
    (*(unsigned long *)ctx)++;
    return SEND_OK;
}

static int join(broker_t *b, size_t depth, bool latest_only, const char *f1, const char *f2)
{
    broker_client_opts_t opts = {depth, latest_only};
    int id = -1;
    if (broker_connect(b, &opts, &id) != BROKER_OK || broker_subscribe(b, id, f1) != BROKER_OK ||
        (f2 != NULL && broker_subscribe(b, id, f2) != BROKER_OK)) {
        fprintf(stderr, "replay: cannot set up client\n");
        exit(2);
    }
    return id;
}

static void publish(broker_t *b, int line, const char *what, unsigned value, bool retain)
{
    char topic[64];
    char text[16];
    snprintf(topic, sizeof topic, "plant/line%d/%s", line, what);
    int len = snprintf(text, sizeof text, "%u", value);
    (void)broker_publish(b, topic, text, (size_t)len, retain);
}

int main(void)
{
    broker_t *b = broker_create();
    if (b == NULL) {
        return 2;
    }
    join(b, 64, false, "plant/#", NULL);                       /* historian */
    join(b, 16, false, "plant/+/alarm", NULL);                 /* alarm panel */
    join(b, 8, true, "plant/+/temperature", "plant/line2/#");  /* wall display */
    int dashboard = -1;

    printf("minute  dashboard  delivered-to-dashboard  live-blocks  live-bytes\n");
    for (unsigned second = 0; second < 600; second++) {
        if (second == 240 || second == 480) {
            if (dashboard >= 0) {
                (void)broker_disconnect(b, dashboard);
            }
            dashboard = join(b, 32, false, "plant/+/temperature", "plant/line1/#");
        }
        for (int line = 1; line <= 3; line++) {
            publish(b, line, "temperature", 180 + second % 7, false);
            publish(b, line, "pressure", 900 + second % 11, false);
            if (second % 30 == 0) {
                publish(b, line, "state", second / 30 % 2, true);
            }
            if (second % 97 == 5) {
                publish(b, line, "alarm", second, false);
            }
        }
        for (int id = 0; id < BROKER_MAX_CLIENTS; id++) {
            (void)broker_poll(b, id, count_send, &delivered[id], 64);
        }
        if (second % 60 == 59) {
            printf("%6u  %9s  %22lu  %11zu  %10zu\n", second / 60 + 1,
                   dashboard >= 0 ? "connected" : "-",
                   dashboard >= 0 ? delivered[dashboard] : 0UL, mt_live_blocks(),
                   mt_live_bytes());
        }
    }
    broker_destroy(b);
    printf("after shutdown: %zu block(s) still allocated\n", mt_live_blocks());
    return 0;
}
