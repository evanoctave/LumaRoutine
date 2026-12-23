/* brokersim - replay the event sequence from the Hall 2 incident log against the session
 * table and print what the broker does. There is no network here: a "link" is just a small
 * record with a number, standing in for one TCP connection of the real daemon. */
#include <stdio.h>
#include <string.h>

#include "broker.h"

typedef struct {
    int      id;
    uint16_t owner;        /* address of the node that opened this connection */
} sim_link_t;

static uint32_t g_now;

static void sim_deliver(void *link, uint16_t addr, const uint8_t *payload, size_t len)
{
    const sim_link_t *l = link;

    if (l == NULL) {
        printf("t=%-4lu   command \"%.*s\" for node 0x%04X: no link to send on\n",
               (unsigned long)g_now, (int)len, (const char *)payload, (unsigned)addr);
        return;
    }
    printf("t=%-4lu   command \"%.*s\" for node 0x%04X sent on link %d (opened by node 0x%04X)%s\n",
           (unsigned long)g_now, (int)len, (const char *)payload, (unsigned)addr, l->id,
           (unsigned)l->owner, (l->owner == addr) ? "" : "   <-- WRONG NODE");
}

static void sim_drop(void *link, uint16_t addr, int reason)
{
    const sim_link_t *l = link;

    printf("t=%-4lu   broker closes link %d (opened by node 0x%04X): %s of session 0x%04X\n",
           (unsigned long)g_now, (l != NULL) ? l->id : -1, (l != NULL) ? (unsigned)l->owner : 0u,
           (reason == BROKER_DROP_TIMEOUT) ? "keepalive timeout" : "takeover", (unsigned)addr);
}

static void node_connects(broker_t *b, sim_link_t *link, uint32_t keepalive_s)
{
    int rc = broker_connect(b, link->owner, link, keepalive_s, g_now);
    printf("t=%-4lu node 0x%04X connects on link %d (keepalive %lu s): %s\n", (unsigned long)g_now,
           (unsigned)link->owner, link->id, (unsigned long)keepalive_s, (rc == BROKER_OK) ? "ok" : "REFUSED");
}

static void operator_sends(broker_t *b, uint16_t addr, const char *command)
{
    printf("t=%-4lu operator: \"%s\" -> node 0x%04X\n", (unsigned long)g_now, command, (unsigned)addr);
    int rc = broker_send(b, addr, (const uint8_t *)command, strlen(command));
    if (rc == BROKER_ENOENT) {
        printf("t=%-4lu   rejected: node 0x%04X is not connected\n", (unsigned long)g_now, (unsigned)addr);
    }
}

static void advance_to(broker_t *b, uint32_t t, uint16_t alive_a, uint16_t alive_b)
{
    /* The daemon ticks once per second; nodes that are alive send a ping every 20 s. */
    while (g_now < t) {
        g_now++;
        if (g_now % 20u == 0) {
            if (alive_a != 0) { (void)broker_touch(b, alive_a, g_now); }
            if (alive_b != 0) { (void)broker_touch(b, alive_b, g_now); }
        }
        (void)broker_tick(b, g_now);
    }
}

int main(int argc, char **argv)
{
    static broker_t broker;
    static sim_link_t link1 = { 1, 0x012A }, link2 = { 2, 0x0133 }, link3 = { 3, 0x0151 },
                      link4 = { 4, 0x012A };
    const broker_ops_t ops = { sim_deliver, sim_drop };

    broker_init(&broker, &ops);

    node_connects(&broker, &link1, 60);            /* dosing pump, hall 2 */
    node_connects(&broker, &link2, 60);            /* tank level */
    operator_sends(&broker, 0x012A, "pump=on");

    /* The pump node loses power at t=30 and stops pinging. */
    advance_to(&broker, 30, 0x012A, 0x0133);
    advance_to(&broker, 150, 0, 0x0133);

    g_now = 150;
    node_connects(&broker, &link3, 60);            /* a new node: door sensor */
    advance_to(&broker, 170, 0x0151, 0x0133);

    operator_sends(&broker, 0x012A, "pump=off");
    operator_sends(&broker, 0x0151, "led=green");

    /* Power is back: the pump node reconnects. */
    advance_to(&broker, 200, 0x0151, 0x0133);
    node_connects(&broker, &link4, 60);
    operator_sends(&broker, 0x0151, "led=red");
    operator_sends(&broker, 0x012A, "pump=on");

    /* "brokersim -d" also prints the broker's internal tables. */
    if (argc > 1 && strcmp(argv[1], "-d") == 0) {
        printf("\nstate at t=%lu:\n", (unsigned long)g_now);
        broker_dump(&broker, stdout);
    } else {
        printf("\n%lu session(s) at t=%lu\n", (unsigned long)broker_session_count(&broker),
               (unsigned long)g_now);
    }
    return 0;
}
