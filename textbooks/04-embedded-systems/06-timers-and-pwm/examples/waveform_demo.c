/* Prints waveforms produced by the HOST MODEL in timer_model.c (not by hardware or QEMU). */
#include <stdio.h>

#include "timer_model.h"

/* Run `ticks` counter clocks; write `new_ccr` just before tick `at` (at < 0: never). */
static void trace(const char *label, timer_model_t *t, int ticks, int at, uint16_t new_ccr)
{
    printf("%-24s", label);
    for (int i = 0; i < ticks; i++) {
        if (i == at) {
            tm_write_ccr(t, new_ccr);
        }
        putchar(tm_output(t) ? '#' : '_');
        if (tm_step(t)) {
            putchar('|');            /* update event */
        }
    }
    putchar('\n');
}

int main(void)
{
    timer_model_t t = {0};

    tm_init(&t, 9u, 3u);
    trace("mode 1 ARR=9 CCR=3", &t, 30, -1, 0u);
    t.mode2 = true;
    tm_init(&t, 9u, 3u);
    trace("mode 2 ARR=9 CCR=3", &t, 30, -1, 0u);
    t.mode2 = false;

    t.center = true;
    tm_init(&t, 5u, 2u);
    trace("center ARR=5 CCR=2", &t, 30, -1, 0u);
    t.center = false;

    puts("\nCCR changed 3 -> 7 while CNT=5:");
    t.ocpe = false;
    tm_init(&t, 9u, 3u);
    trace("  OCPE=0 (immediate)", &t, 30, 5, 7u);
    t.ocpe = true;
    tm_init(&t, 9u, 3u);
    trace("  OCPE=1 (preloaded)", &t, 30, 5, 7u);

    puts("\nARR lowered 999 -> 499 while CNT=700, 16-bit counter:");
    for (int arpe = 0; arpe <= 1; arpe++) {
        t.arpe = (arpe != 0);
        tm_init(&t, 999u, 0u);
        for (int i = 0; i < 700; i++) {
            (void)tm_step(&t);
        }
        tm_write_arr(&t, 499u);
        long n = 1;
        while (!tm_step(&t)) {
            n++;
        }
        printf("  ARPE=%d: next update after %ld counts\n", arpe, n);
    }
    return 0;
}
