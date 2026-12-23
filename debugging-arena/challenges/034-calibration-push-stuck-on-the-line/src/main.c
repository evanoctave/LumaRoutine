/* calpush - end-of-line tool: writes the calibration table into one sensor module after
 * another. This host build talks to the simulated module.
 *
 *   usage: calpush [MODULES [TRACEFILE]]      (default: 3000 modules, trace to /dev/null)
 */
#include "module_sim.h"
#include "pusher.h"

#include <stdio.h>
#include <stdlib.h>

#define TABLE_BYTES 1024u

/* The line's traceability log: one line for every flow-control event. */
static void trace_event(void *ctx, push_event_t ev, unsigned in_flight)
{
    static const char *const name[] = { "window-full", "draining", "done" };
    FILE *trace = ctx;

    fprintf(trace, "%s in_flight=%u\n", name[ev], in_flight);
    fflush(trace);
}

int main(int argc, char **argv)
{
    const long  modules = (argc > 1) ? strtol(argv[1], NULL, 10) : 3000;
    const char *path = (argc > 2) ? argv[2] : "/dev/null";
    uint8_t     table[TABLE_BYTES];
    pusher_t    pusher;
    module_sim_t module;
    FILE       *trace = fopen(path, "w");

    if (trace == NULL) {
        perror(path);
        return 2;
    }
    for (unsigned i = 0; i < TABLE_BYTES; i++) {
        table[i] = (uint8_t)(i * 7u + 3u);
    }
    if (pusher_init(&pusher, module_sim_send, &module, trace_event, trace) != PUSH_OK ||
        module_sim_start(&module, &pusher, 0x5eedu) != 0) {
        fputs("calpush: start-up failed\n", stderr);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("calpush: %ld modules, %u bytes each\n", modules, TABLE_BYTES);

    for (long i = 1; i <= modules; i++) {
        const int rc = pusher_push(&pusher, table, sizeof table);
        if (rc != PUSH_OK) {
            fprintf(stderr, "calpush: module %ld failed (%d)\n", i, rc);
            return 1;
        }
        if (i % 250 == 0) {
            printf("calpush: %ld modules done, %u blocks acknowledged\n", i,
                   pusher_acked_total(&pusher));
        }
    }
    module_sim_stop(&module);
    pusher_destroy(&pusher);
    fclose(trace);
    puts("calpush: batch complete");
    return 0;
}
