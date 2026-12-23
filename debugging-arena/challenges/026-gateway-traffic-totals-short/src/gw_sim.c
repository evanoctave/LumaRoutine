/* gwsim - bench load generator for the gateway receive path.
 *
 * Starts the same number of receive workers as the production gateway and feeds each of them
 * a fixed number of pre-built frames, then prints what the generator sent next to what the
 * gateway says it received.
 *
 *   gwsim [workers] [frames-per-worker]       defaults: 4 workers, 500000 frames each
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "gw_frame.h"
#include "gw_ingest.h"
#include "gw_stats.h"

#define SIM_LINKS      4u
#define SIM_VARIANTS   8u       /* distinct frames per worker; reused round-robin */
#define SIM_MAX_WORKERS 16u

typedef struct {
    unsigned id;
    unsigned long frames;
    uint64_t sent_ok;           /* frames generated with a good checksum */
    uint64_t sent_bytes;        /* payload bytes of those frames */
    uint64_t sent_bad;          /* frames generated with a damaged checksum */
} worker_t;

static void *worker_main(void *arg)
{
    worker_t *w = arg;
    uint8_t wire[SIM_VARIANTS][GW_MAX_FRAME];
    size_t wire_len[SIM_VARIANTS];
    size_t payload_len[SIM_VARIANTS];
    int damaged[SIM_VARIANTS];

    for (unsigned v = 0; v < SIM_VARIANTS; v++) {
        uint8_t payload[GW_MAX_PAYLOAD];
        payload_len[v] = 8u + 4u * v;
        for (size_t i = 0; i < payload_len[v]; i++) {
            payload[i] = (uint8_t)(w->id * 31u + v * 7u + i);
        }
        uint8_t link = (uint8_t)((w->id + v) % SIM_LINKS);
        wire_len[v] = gw_frame_encode(link, payload, payload_len[v], wire[v], sizeof wire[v]);
        damaged[v] = (v == SIM_VARIANTS - 1u);          /* one frame in eight arrives damaged */
        if (damaged[v]) {
            wire[v][wire_len[v] - 1u] ^= 0x5Au;
        }
    }

    for (unsigned long n = 0; n < w->frames; n++) {
        unsigned v = (unsigned)(n % SIM_VARIANTS);
        (void)gw_ingest(wire[v], wire_len[v], NULL);
        if (damaged[v]) {
            w->sent_bad++;
        } else {
            w->sent_ok++;
            w->sent_bytes += payload_len[v];
        }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    unsigned workers = 4u;
    unsigned long frames = 500000ul;
    if (argc > 1) {
        workers = (unsigned)strtoul(argv[1], NULL, 10);
    }
    if (argc > 2) {
        frames = strtoul(argv[2], NULL, 10);
    }
    if (workers == 0u || workers > SIM_MAX_WORKERS || frames == 0ul) {
        fprintf(stderr, "usage: gwsim [workers 1..%u] [frames-per-worker]\n", SIM_MAX_WORKERS);
        return 2;
    }

    gw_stats_init();

    pthread_t tid[SIM_MAX_WORKERS];
    worker_t w[SIM_MAX_WORKERS];
    for (unsigned i = 0; i < workers; i++) {
        w[i] = (worker_t){ .id = i, .frames = frames };
        if (pthread_create(&tid[i], NULL, worker_main, &w[i]) != 0) {
            fprintf(stderr, "gwsim: cannot start worker %u\n", i);
            return 2;
        }
    }
    uint64_t sent_ok = 0, sent_bytes = 0, sent_bad = 0;
    for (unsigned i = 0; i < workers; i++) {
        pthread_join(tid[i], NULL);
        sent_ok += w[i].sent_ok;
        sent_bytes += w[i].sent_bytes;
        sent_bad += w[i].sent_bad;
    }

    char table[1024];
    (void)gw_stats_format(table, sizeof table);
    gw_link_stats_t total;
    gw_stats_totals(&total);

    printf("gwsim: %u worker(s), %lu frame(s) each\n\n%s\n", workers, frames, table);
    printf("                 generator      gateway   difference\n");
    printf("good frames   %12llu %12llu %12lld\n", (unsigned long long)sent_ok,
           (unsigned long long)total.frames, (long long)(total.frames - sent_ok));
    printf("payload bytes %12llu %12llu %12lld\n", (unsigned long long)sent_bytes,
           (unsigned long long)total.bytes, (long long)(total.bytes - sent_bytes));
    printf("bad checksum  %12llu %12llu %12lld\n", (unsigned long long)sent_bad,
           (unsigned long long)total.crc_errors, (long long)(total.crc_errors - sent_bad));

    int exact = (total.frames == sent_ok && total.bytes == sent_bytes && total.crc_errors == sent_bad);
    printf("\n%s\n", exact ? "counters match the generator" : "COUNTERS DO NOT MATCH THE GENERATOR");
    return exact ? 0 : 1;
}
