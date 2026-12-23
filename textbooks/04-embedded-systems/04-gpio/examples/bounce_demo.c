/* Worked example, part 2: feed one bouncing waveform to a naive edge counter and to the three
 * debouncers of debounce.c, and print what each of them believes happened. Host program. */
#include <stdio.h>

#include "bounce_wave.h"
#include "debounce.h"

#define CONFIRM_MS 10u     /* integrator span / FSM confirmation count / lock-out, at 1 ms samples */

static void print_row(const char *name, const char *levels, int presses, int first_press_ms)
{
    printf("%-11s ", name);
    for (int t = 0; t < BOUNCE_WAVE_LEN; t++) {
        putchar(levels[t] == '1' ? '-' : '_');
    }
    printf("  presses=%d", presses);
    if (first_press_ms >= 0) {
        printf("  first at t=%d ms", first_press_ms);
    }
    putchar('\n');
}

int main(void)
{
    static const char wave[] = BOUNCE_WAVE;
    char out_lock[BOUNCE_WAVE_LEN + 1] = { 0 };
    char out_integ[BOUNCE_WAVE_LEN + 1] = { 0 };
    char out_fsm[BOUNCE_WAVE_LEN + 1] = { 0 };
    int n_raw = 0, n_lock = 0, n_integ = 0, n_fsm = 0;
    int t_raw = -1, t_lock = -1, t_integ = -1, t_fsm = -1;

    db_lockout_t lock;
    db_integrator_t integ;
    db_fsm_t fsm;
    db_lockout_init(&lock, false, CONFIRM_MS);
    db_integrator_init(&integ, false, (uint8_t)CONFIRM_MS);
    db_fsm_init(&fsm, (uint8_t)CONFIRM_MS);

    bool prev_raw = false, prev_lock = false, prev_integ = false;
    for (int t = 0; t < BOUNCE_WAVE_LEN; t++) {
        const bool raw = (wave[t] == '1');

        if (raw && !prev_raw) { n_raw++; if (t_raw < 0) { t_raw = t; } }
        prev_raw = raw;

        const bool s_lock = db_lockout_update(&lock, raw, (uint32_t)t);
        if (s_lock && !prev_lock) { n_lock++; if (t_lock < 0) { t_lock = t; } }
        prev_lock = s_lock;
        out_lock[t] = s_lock ? '1' : '0';

        const bool s_integ = db_integrator_update(&integ, raw);
        if (s_integ && !prev_integ) { n_integ++; if (t_integ < 0) { t_integ = t; } }
        prev_integ = s_integ;
        out_integ[t] = s_integ ? '1' : '0';

        if (db_fsm_update(&fsm, raw) == DB_EVENT_PRESS) { n_fsm++; if (t_fsm < 0) { t_fsm = t; } }
        out_fsm[t] = db_fsm_is_pressed(&fsm) ? '1' : '0';
    }

    printf("one sample per column, 1 ms per sample, %d ms total; '-' = closed, '_' = open\n",
           BOUNCE_WAVE_LEN);
    printf("%-11s ", "t (x10 ms)");
    for (int t = 0; t < BOUNCE_WAVE_LEN; t++) {
        putchar(t % 10 == 0 ? (char)('0' + (t / 10) % 10) : ' ');
    }
    putchar('\n');
    print_row("raw", wave, n_raw, t_raw);
    print_row("lock-out", out_lock, n_lock, t_lock);
    print_row("integrator", out_integ, n_integ, t_integ);
    print_row("fsm", out_fsm, n_fsm, t_fsm);
    printf("truth: the button was pressed once, starting at t=30 ms\n");
    return 0;
}
