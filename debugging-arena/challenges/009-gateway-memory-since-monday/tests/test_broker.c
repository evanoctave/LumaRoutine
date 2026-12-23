/**
 * @file test_broker.c
 * @brief Tests for the broker, through its public interface only. READ-ONLY: do not edit.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "broker.h"
#include "check.h"
#include "memtrack.h"

typedef struct inbox {
    unsigned long count;
    char last_topic[128];
    char last_payload[64];
    send_status_t answer;
} inbox_t;

static send_status_t receive(void *ctx, const char *topic, const void *payload, size_t len)
{
    inbox_t *in = ctx;
    if (in->answer != SEND_OK) {
        return in->answer;
    }
    in->count++;
    snprintf(in->last_topic, sizeof in->last_topic, "%s", topic);
    snprintf(in->last_payload, sizeof in->last_payload, "%.*s", (int)len, (const char *)payload);
    return SEND_OK;
}

static int join(broker_t *b, size_t depth, bool latest_only)
{
    broker_client_opts_t opts = {depth, latest_only};
    int id = -1;
    CHECK_EQ(BROKER_OK, broker_connect(b, &opts, &id));
    return id;
}

static broker_status_t pub(broker_t *b, const char *topic, const char *text, bool retain)
{
    return broker_publish(b, topic, text, strlen(text), retain);
}

static size_t drain(broker_t *b, int id, inbox_t *in)
{
    return broker_poll(b, id, receive, in, 1000);
}

static void test_routing(void)
{
    size_t start = mt_live_blocks();
    broker_t *b = broker_create();
    inbox_t in = {0};
    int id = join(b, 8, false);
    CHECK_EQ(BROKER_OK, broker_subscribe(b, id, "plant/+/temperature"));
    CHECK_EQ(BROKER_ERR_ARG, broker_subscribe(b, id, "plant/#/x"));
    CHECK_EQ(BROKER_OK, pub(b, "plant/line1/temperature", "181", false));
    CHECK_EQ(BROKER_OK, pub(b, "plant/line1/pressure", "900", false));
    CHECK_EQ(1, drain(b, id, &in));
    CHECK(strcmp(in.last_topic, "plant/line1/temperature") == 0);
    CHECK(strcmp(in.last_payload, "181") == 0);
    CHECK_EQ(BROKER_OK, broker_unsubscribe(b, id, "plant/+/temperature"));
    CHECK_EQ(BROKER_OK, pub(b, "plant/line1/temperature", "182", false));
    CHECK_EQ(0, drain(b, id, &in));
    broker_destroy(b);
    CHECK_EQ(start, mt_live_blocks());
}

/* A long-running gateway: the heap must be as full after the ten thousandth round as it was
 * before the first. */
static void test_steady_state(void)
{
    size_t start = mt_live_blocks();
    broker_t *b = broker_create();
    inbox_t all = {0}, some = {0}, latest = {0};
    int historian = join(b, 16, false);
    int dashboard = join(b, 16, false);
    int display = join(b, 16, true);
    CHECK_EQ(BROKER_OK, broker_subscribe(b, historian, "plant/#"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, dashboard, "plant/+/temperature"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, dashboard, "plant/line1/#"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, display, "plant/+/temperature"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, display, "plant/#"));
    size_t idle = mt_live_blocks();

    for (int round = 0; round < 10000; round++) {
        (void)pub(b, "plant/line1/temperature", "181", false);
        (void)pub(b, "plant/line2/temperature", "179", false);
        (void)pub(b, "plant/line1/pressure", "905", false);
        drain(b, historian, &all);
        drain(b, dashboard, &some);
        drain(b, display, &latest);
    }
    CHECK_EQ(30000, all.count);
    CHECK_EQ(30000, some.count); /* overlapping filters, still one copy each */
    CHECK_EQ(30000, latest.count);
    if (mt_live_blocks() != idle) {
        printf("    %zu block(s) more than before the first publish, every queue empty\n",
               mt_live_blocks() - idle);
    }
    CHECK_EQ(idle, mt_live_blocks());
    broker_destroy(b);
    CHECK_EQ(start, mt_live_blocks());
}

static void test_slow_and_latest_only_clients(void)
{
    size_t start = mt_live_blocks();
    broker_t *b = broker_create();
    inbox_t slow = {0}, latest = {0};
    int s = join(b, 4, false);
    int l = join(b, 4, true);
    CHECK_EQ(BROKER_OK, broker_subscribe(b, s, "a/+"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, s, "a/#"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, l, "a/+"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, l, "a/#"));
    char text[16];
    for (int i = 0; i < 100; i++) {
        snprintf(text, sizeof text, "%d", i);
        (void)pub(b, "a/x", text, false);
    }
    CHECK_EQ(4, broker_pending(b, s));
    CHECK_EQ(96, broker_dropped(b, s));
    CHECK_EQ(1, broker_pending(b, l));
    CHECK_EQ(4, drain(b, s, &slow));
    CHECK_EQ(1, drain(b, l, &latest));
    CHECK(strcmp(slow.last_payload, "99") == 0);
    CHECK(strcmp(latest.last_payload, "99") == 0);
    broker_destroy(b);
    CHECK_EQ(start, mt_live_blocks());
}

static void test_retained(void)
{
    size_t start = mt_live_blocks();
    broker_t *b = broker_create();
    inbox_t in = {0};
    CHECK_EQ(BROKER_OK, pub(b, "a/state", "run", true));
    CHECK_EQ(BROKER_OK, pub(b, "a/state", "stop", true));
    int id = join(b, 8, false);
    size_t idle = mt_live_blocks();
    CHECK_EQ(BROKER_OK, broker_subscribe(b, id, "a/+"));
    CHECK_EQ(BROKER_OK, broker_subscribe(b, id, "a/#"));
    size_t got = drain(b, id, &in);
    CHECK(got == 1 || got == 2);
    CHECK(strcmp(in.last_payload, "stop") == 0);
    CHECK_EQ(BROKER_OK, broker_publish(b, "a/state", NULL, 0, true));
    drain(b, id, &in);
    /* two more filter strings, one retained message fewer */
    CHECK_EQ(idle + 2 - 1, mt_live_blocks());
    broker_destroy(b);
    CHECK_EQ(start, mt_live_blocks());
}

static void test_busy_error_and_disconnect(void)
{
    size_t start = mt_live_blocks();
    broker_t *b = broker_create();
    inbox_t in = {0};
    for (int round = 0; round < 200; round++) {
        int id = join(b, 8, false);
        CHECK_EQ(BROKER_OK, broker_subscribe(b, id, "a/+"));
        CHECK_EQ(BROKER_OK, broker_subscribe(b, id, "+/x"));
        (void)pub(b, "a/x", "1", false);
        (void)pub(b, "a/y", "2", false);
        in.answer = SEND_BUSY;
        CHECK_EQ(0, drain(b, id, &in));
        CHECK_EQ(2, broker_pending(b, id));
        if (round % 2 == 0) {
            in.answer = SEND_ERROR;
            drain(b, id, &in);
            CHECK_EQ(BROKER_ERR_NOCLIENT, broker_disconnect(b, id));
        } else {
            CHECK_EQ(BROKER_OK, broker_disconnect(b, id));
        }
        in.answer = SEND_OK;
    }
    CHECK_EQ(start + 1, mt_live_blocks()); /* the broker itself */
    broker_destroy(b);
    CHECK_EQ(start, mt_live_blocks());
}

static void test_allocation_failures(void)
{
    size_t start = mt_live_blocks();
    for (long nth = 0; nth < 12; nth++) {
        mt_fail_after(nth);
        broker_t *b = broker_create();
        if (b != NULL) {
            broker_client_opts_t opts = {4, false};
            inbox_t in = {0};
            int id = -1;
            if (broker_connect(b, &opts, &id) == BROKER_OK) {
                (void)broker_subscribe(b, id, "a/#");
                (void)broker_subscribe(b, id, "a/+");
                for (int i = 0; i < 6; i++) {
                    (void)pub(b, "a/x", "v", i % 2 == 0);
                }
                drain(b, id, &in);
            }
            broker_destroy(b);
        }
        mt_fail_after(-1);
        if (mt_live_blocks() != start) {
            printf("    failing allocation request %ld: %zu block(s) left\n", nth + 1,
                   mt_live_blocks() - start);
            CHECK_EQ(start, mt_live_blocks());
            break;
        }
    }
}

int main(void)
{
    RUN(test_routing);
    RUN(test_steady_state);
    RUN(test_slow_and_latest_only_clients);
    RUN(test_retained);
    RUN(test_busy_error_and_disconnect);
    RUN(test_allocation_failures);
    return check_report();
}
