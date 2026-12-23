/* Unit tests of the session table, through the public interface only (plus the callbacks).
 * Exit status 0 only when every check passes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "broker.h"

static int g_failures;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                        \
            return;                                                              \
        }                                                                        \
    } while (0)

/* ---------------------------------------------------------------- recording transport */

static char g_link[8192];                 /* every connection is a distinct address */

static struct {
    unsigned delivers, drops, timeouts, takeovers;
    void    *last_link;
    uint16_t last_addr;
    void    *dropped_link[64];
    uint16_t dropped_addr[64];
    int      dropped_reason[64];
} g_rec;

static void rec_deliver(void *link, uint16_t addr, const uint8_t *payload, size_t len)
{
    (void)payload;
    (void)len;
    g_rec.delivers++;
    g_rec.last_link = link;
    g_rec.last_addr = addr;
}

static void rec_drop(void *link, uint16_t addr, int reason)
{
    unsigned i = g_rec.drops % 64u;
    g_rec.dropped_link[i] = link;
    g_rec.dropped_addr[i] = addr;
    g_rec.dropped_reason[i] = reason;
    g_rec.drops++;
    if (reason == BROKER_DROP_TIMEOUT) {
        g_rec.timeouts++;
    } else {
        g_rec.takeovers++;
    }
}

static broker_t g_broker;

static broker_t *fresh(void)
{
    static const broker_ops_t ops = { rec_deliver, rec_drop };
    memset(&g_rec, 0, sizeof g_rec);
    broker_init(&g_broker, &ops);
    return &g_broker;
}

static int send_to(broker_t *b, uint16_t addr)
{
    static const uint8_t cmd[] = "x";
    return broker_send(b, addr, cmd, 1);
}

/* ---------------------------------------------------------------- basic behaviour */

static void test_connect_send_disconnect(void)
{
    broker_t *b = fresh();
    CHECK(broker_connect(b, 0x0101, &g_link[1], 30, 0) == BROKER_OK);
    CHECK(broker_connect(b, 0x0102, &g_link[2], 30, 0) == BROKER_OK);
    CHECK(send_to(b, 0x0102) == BROKER_OK);
    CHECK(g_rec.last_link == &g_link[2]);
    CHECK(broker_disconnect(b, 0x0101) == BROKER_OK);
    CHECK(send_to(b, 0x0101) == BROKER_ENOENT);
    CHECK(broker_disconnect(b, 0x0101) == BROKER_ENOENT);
    CHECK(broker_session_count(b) == 1);
}

static void test_takeover_moves_the_session(void)
{
    broker_t *b = fresh();
    CHECK(broker_connect(b, 0x0200, &g_link[1], 30, 0) == BROKER_OK);
    CHECK(broker_connect(b, 0x0200, &g_link[2], 30, 5) == BROKER_OK);
    CHECK(g_rec.takeovers == 1 && g_rec.dropped_link[0] == &g_link[1]);
    CHECK(send_to(b, 0x0200) == BROKER_OK);
    CHECK(g_rec.last_link == &g_link[2]);
    CHECK(broker_session_count(b) == 1);
}

static void test_keepalive_deadline_and_wrap(void)
{
    broker_t *b = fresh();
    uint32_t t0 = 0xFFFFFFF0u;
    CHECK(broker_connect(b, 0x0300, &g_link[1], 20, t0) == BROKER_OK);   /* expires t0 + 30 */
    CHECK(broker_tick(b, t0 + 29u) == 0);
    CHECK(broker_touch(b, 0x0300, t0 + 29u) == BROKER_OK);
    CHECK(broker_tick(b, t0 + 58u) == 0);
    CHECK(broker_tick(b, t0 + 59u) == 1);
    CHECK(g_rec.timeouts == 1 && g_rec.dropped_link[0] == &g_link[1]);
    CHECK(broker_session_count(b) == 0);
}

/* ---------------------------------------------------------------- after a session has ended */

static void test_expired_node_is_gone(void)
{
    broker_t *b = fresh();
    CHECK(broker_connect(b, 0x012A, &g_link[1], 10, 0) == BROKER_OK);
    CHECK(broker_tick(b, 100) == 1);
    CHECK(!broker_is_connected(b, 0x012A));
    CHECK(send_to(b, 0x012A) == BROKER_ENOENT);
    CHECK(g_rec.delivers == 0);
    CHECK(broker_touch(b, 0x012A, 101) == BROKER_ENOENT);
    CHECK(broker_disconnect(b, 0x012A) == BROKER_ENOENT);
}

static void test_new_node_after_an_expiry(void)
{
    broker_t *b = fresh();
    CHECK(broker_connect(b, 0x012A, &g_link[1], 10, 0) == BROKER_OK);
    CHECK(broker_tick(b, 100) == 1);
    CHECK(broker_connect(b, 0x0151, &g_link[3], 60, 100) == BROKER_OK);
    CHECK(send_to(b, 0x012A) == BROKER_ENOENT);
    CHECK(g_rec.delivers == 0);
    CHECK(send_to(b, 0x0151) == BROKER_OK);
    CHECK(g_rec.last_link == &g_link[3]);

    /* The first node comes back: that must not disturb the second one. */
    CHECK(broker_connect(b, 0x012A, &g_link[4], 10, 120) == BROKER_OK);
    CHECK(g_rec.takeovers == 0);
    CHECK(broker_session_count(b) == 2);
    CHECK(send_to(b, 0x0151) == BROKER_OK && g_rec.last_link == &g_link[3]);
    CHECK(send_to(b, 0x012A) == BROKER_OK && g_rec.last_link == &g_link[4]);
}

static void test_many_short_lived_nodes(void)
{
    broker_t *b = fresh();
    uint32_t now = 0;
    for (unsigned n = 0; n < 2000; n++) {
        uint16_t addr = (uint16_t)(0x1000u + n * 7u);
        CHECK(broker_connect(b, addr, &g_link[n], 4, now) == BROKER_OK);
        CHECK(send_to(b, addr) == BROKER_OK && g_rec.last_link == &g_link[n]);
        now += 10;
        CHECK(broker_tick(b, now) == 1);
        CHECK(send_to(b, addr) == BROKER_ENOENT);
    }
}

/* ---------------------------------------------------------------- random churn against a model */

#define NODES 48

static struct {
    int      up;
    void    *link;
    uint32_t keepalive, deadline;
} g_model[NODES];

static uint32_t g_rng;

static unsigned rnd(unsigned n)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (unsigned)(g_rng % n);
}

static void churn(uint32_t seed)
{
    broker_t *b = fresh();
    uint32_t now = 1000;
    unsigned up = 0, next_link = 0;

    g_rng = seed;
    memset(g_model, 0, sizeof g_model);
    for (unsigned step = 0; step < 6000; step++) {
        unsigned n = rnd(NODES);
        uint16_t addr = (uint16_t)(0x0100u + n * 3u);
        switch (rnd(6)) {
        case 0: {
            void *link = &g_link[next_link++];
            uint32_t ka = 5u + rnd(20);
            unsigned takeovers = g_rec.takeovers;
            int expect = (g_model[n].up || up < BROKER_MAX_SESSIONS) ? BROKER_OK : BROKER_EFULL;
            CHECK(broker_connect(b, addr, link, ka, now) == expect);
            CHECK(g_rec.takeovers == takeovers + (g_model[n].up ? 1u : 0u));
            if (g_model[n].up) {
                CHECK(g_rec.dropped_link[(g_rec.drops - 1u) % 64u] == g_model[n].link);
            }
            if (expect == BROKER_OK) {
                up += g_model[n].up ? 0u : 1u;
                g_model[n].up = 1;
                g_model[n].link = link;
                g_model[n].keepalive = ka;
                g_model[n].deadline = now + ka + ka / 2u;
            }
            break;
        }
        case 1:
            CHECK(broker_disconnect(b, addr) == (g_model[n].up ? BROKER_OK : BROKER_ENOENT));
            if (g_model[n].up) {
                g_model[n].up = 0;
                up--;
            }
            break;
        case 2:
            CHECK(broker_touch(b, addr, now) == (g_model[n].up ? BROKER_OK : BROKER_ENOENT));
            if (g_model[n].up) {
                g_model[n].deadline = now + g_model[n].keepalive + g_model[n].keepalive / 2u;
            }
            break;
        case 3:
        case 4: {
            unsigned delivers = g_rec.delivers;
            CHECK(broker_send(b, addr, (const uint8_t *)"x", 1) ==
                  (g_model[n].up ? BROKER_OK : BROKER_ENOENT));
            CHECK(g_rec.delivers == delivers + (g_model[n].up ? 1u : 0u));
            if (g_model[n].up) {
                CHECK(g_rec.last_link == g_model[n].link && g_rec.last_addr == addr);
            }
            break;
        }
        default: {
            unsigned first = g_rec.drops, expired = 0;
            now += rnd(4);
            unsigned dropped = broker_tick(b, now);
            for (unsigned d = first; d < g_rec.drops; d++) {
                unsigned m = (g_rec.dropped_addr[d % 64u] - 0x0100u) / 3u;
                CHECK(m < NODES && g_model[m].up);
                CHECK(g_rec.dropped_reason[d % 64u] == BROKER_DROP_TIMEOUT);
                CHECK(g_rec.dropped_link[d % 64u] == g_model[m].link);
                CHECK(now >= g_model[m].deadline);
                g_model[m].up = 0;
                up--;
                expired++;
            }
            CHECK(dropped == expired);
            for (unsigned m = 0; m < NODES; m++) {
                CHECK(!g_model[m].up || now < g_model[m].deadline);
            }
            break;
        }
        }
        CHECK(broker_session_count(b) == up);
        CHECK(broker_is_connected(b, addr) == (g_model[n].up != 0));
    }
}

static void test_random_churn(void)
{
    for (uint32_t seed = 1; seed <= 20; seed++) {
        int before = g_failures;
        churn(seed * 2654435761u);
        if (g_failures != before) {
            return;
        }
    }
}

int main(void)
{
    static const struct {
        const char *name;
        void (*fn)(void);
    } tests[] = {
        { "connect, send, disconnect", test_connect_send_disconnect },
        { "takeover moves the session", test_takeover_moves_the_session },
        { "keepalive deadline and time wrap", test_keepalive_deadline_and_wrap },
        { "an expired node is gone", test_expired_node_is_gone },
        { "a new node after an expiry", test_new_node_after_an_expiry },
        { "many short-lived nodes", test_many_short_lived_nodes },
        { "random churn against a model", test_random_churn },
    };
    unsigned failed = 0;

    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int before = g_failures;
        tests[i].fn();
        printf("%s  %s\n", (g_failures == before) ? "ok  " : "FAIL", tests[i].name);
        failed += (g_failures != before) ? 1u : 0u;
    }
    printf("%u test(s) failed\n", failed);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
