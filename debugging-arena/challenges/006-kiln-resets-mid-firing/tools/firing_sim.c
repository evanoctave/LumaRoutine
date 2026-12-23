/**
 * @file firing_sim.c
 * @brief Replays a firing on the host: the HMI panel sends setpoint commands at 5 Hz, the
 *        RS-485 line damages a fraction of them, the control loop consumes what arrives.
 *        READ-ONLY part of the challenge.
 *
 * usage: firing_sim <hours> <damaged lines per 10000>
 *
 * The controller's heap is 48 KiB; the simulator applies the same limit through memtrack's
 * quota so that running out of heap shows up here the way it does on the unit (where the
 * out-of-memory handler resets the controller).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmd.h"
#include "link.h"
#include "memtrack.h"

#define HEAP_BYTES (48u * 1024u)
#define LINES_PER_HOUR (5u * 3600u)

static uint32_t rng_state = 0x1234ABCDu;

/* xorshift32: small, deterministic, identical on every platform. */
static uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <hours> <damaged lines per 10000>\n", argv[0]);
        return 2;
    }
    unsigned hours = (unsigned)strtoul(argv[1], NULL, 10);
    unsigned damage = (unsigned)strtoul(argv[2], NULL, 10);

    mt_set_quota(HEAP_BYTES);
    cmd_link_t *link = link_create(8);
    if (link == NULL) {
        return 2;
    }

    printf("firing: %u h, %u of 10000 lines damaged in transit, heap %u bytes\n", hours, damage,
           HEAP_BYTES);
    printf("%5s %9s %9s %8s %8s %8s\n", "hour", "lines", "rejected", "pending", "blocks",
           "bytes");

    unsigned long lines = 0;
    for (unsigned hour = 1; hour <= hours; hour++) {
        for (unsigned i = 0; i < LINES_PER_HOUR; i++) {
            char body[48];
            char line[64];
            uint32_t r = rng_next();
            snprintf(body, sizeof body, "Z%u,setpoint,%u.%u,C", 1 + (unsigned)(r % 4),
                     600 + (unsigned)((r >> 8) % 700), (unsigned)((r >> 20) % 10));
            snprintf(line, sizeof line, "$%s*%02X\r\n", body,
                     cmd_checksum(body, strlen(body)));
            if (rng_next() % 10000u < damage) {
                /* One bit of one character flipped by a switching transient. */
                size_t at = 1 + rng_next() % strlen(body);
                line[at] = (char)(line[at] ^ (1 << (rng_next() % 5)));
            }

            cmd_status_t status = link_receive_line(link, line);
            lines++;
            if (status == CMD_ERR_NOMEM) {
                printf("%5u %9lu %9lu %8lu %8lu %8lu\n", hour, lines,
                       lines - link_count(link, CMD_OK), (unsigned long)link_pending(link),
                       (unsigned long)mt_live_blocks(), (unsigned long)mt_live_bytes());
                printf("OUT OF HEAP in hour %u after %lu lines: the controller resets here "
                       "and the firing is lost\n", hour, lines);
                return 1;
            }
            cmd_free(link_next_command(link)); /* control loop applies it */
        }
        if (hour % 3 == 0 || hour == hours) {
            printf("%5u %9lu %9lu %8lu %8lu %8lu\n", hour, lines,
                   lines - link_count(link, CMD_OK), (unsigned long)link_pending(link),
                   (unsigned long)mt_live_blocks(), (unsigned long)mt_live_bytes());
        }
    }
    link_destroy(link);
    printf("firing completed\n");
    return 0;
}
