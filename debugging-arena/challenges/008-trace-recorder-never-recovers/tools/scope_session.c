/**
 * @file scope_session.c
 * @brief Replays a commissioning session against the trace recorder: a list of captures as
 *        an engineer would take them with the PC tool's scope page. READ-ONLY.
 *
 * usage: scope_session [samples ...]      (default: the session from the support ticket)
 *
 * The drive's diagnostics heap is 256 KiB; memtrack's quota enforces the same limit here.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memtrack.h"
#include "trace.h"

#define DIAG_HEAP_BYTES (256u * 1024u)

/* 2000 samples = 0.25 s at the 8 kHz current loop. The third capture is the one that was
 * left running. */
static const unsigned long default_session[] = {2000, 6000, 50000, 6000, 6000, 6000,
                                                2000, 2000, 1000,  400,  2000};

static void run_capture(trace_rec_t *rec, int number, unsigned long wanted)
{
    trace_capture_t *capture = NULL;
    trace_status_t status = trace_start(rec, 1);
    unsigned long pushed = 0;

    while (status == TRACE_OK && pushed < wanted) {
        trace_sample_t s;
        memset(&s, 0, sizeof s);
        s.tick = (uint32_t)pushed;
        s.iq_ma = (int16_t)(pushed % 500);
        status = trace_push(rec, &s);
        if (status == TRACE_OK) {
            pushed++;
        }
    }
    if (status == TRACE_OK) {
        status = trace_stop(rec, &capture);
    }

    printf("%7d %9lu  ", number, wanted);
    if (status == TRACE_OK) {
        printf("%-34s", "ok");
    } else if (status == TRACE_ERR_NOMEM) {
        char text[48];
        snprintf(text, sizeof text, "OUT OF TRACE MEMORY at sample %lu", pushed + 1);
        printf("%-34s", text);
    } else {
        printf("%-34s", "error");
    }
    trace_capture_free(capture); /* the PC tool has downloaded it */
    printf(" %9lu\n", (unsigned long)mt_live_bytes());
}

int main(int argc, char **argv)
{
    mt_set_quota(DIAG_HEAP_BYTES);
    trace_rec_t *rec = trace_create();
    if (rec == NULL) {
        return 2;
    }

    printf("diagnostics heap: %u bytes\n", DIAG_HEAP_BYTES);
    printf("%7s %9s  %-34s %9s\n", "capture", "samples", "result", "heap used");
    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            run_capture(rec, i, strtoul(argv[i], NULL, 10));
        }
    } else {
        for (size_t i = 0; i < sizeof default_session / sizeof default_session[0]; i++) {
            run_capture(rec, (int)i + 1, default_session[i]);
        }
    }
    trace_destroy(rec);
    return 0;
}
