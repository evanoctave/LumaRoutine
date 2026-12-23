/* Firmware test, run under QEMU. An interrupt at irregular intervals raises STOP and occlusion
 * requests while the main loop doses; every request must be acted on. A new request of one
 * kind is raised only after the previous one was handled, so none may merge or vanish.
 * Do not edit: `make test` must pass with this file unchanged. */
#include "pump.h"
#include "systick.h"
#include "uart_console.h"

#define REQUESTS 1500u              /* of each kind */
#define LIMIT    50u                /* interrupts a request may stay unanswered */

typedef struct {
    void (*raise)(void);
    uint32_t raised, waiting, lost;
} source_t;

static volatile source_t s_stop = { pump_isr_stop_button, 0u, 0u, 0u };
static volatile source_t s_occl = { pump_isr_occlusion, 0u, 0u, 0u };
static uint32_t s_rand = 1u, s_turn;

static void service(volatile source_t *src, uint32_t handled)
{
    if (src->raised == handled + src->lost) {
        if (src->raised < REQUESTS) {
            src->raised++;
            src->waiting = 0u;
            src->raise();
        }
    } else if (++src->waiting > LIMIT) {
        src->lost++;
    }
}

void SysTick_Handler(void);
void SysTick_Handler(void)
{
    s_rand = s_rand * 1664525u + 1013904223u;
    SYST_RVR = 200u + ((s_rand >> 12) % 1100u);
    if (++s_turn % 2u) {
        service(&s_stop, pump_stats()->stops_handled);
    } else {
        service(&s_occl, pump_stats()->occlusions_handled);
    }
}

static void line(const char *name, uint32_t raised, uint32_t handled, uint32_t lost)
{
    console_puts(name);
    console_puts(": raised ");
    console_put_u32(raised);
    console_puts(", handled ");
    console_put_u32(handled);
    console_puts(", lost ");
    console_put_u32(lost);
    console_puts("\n");
}

int main(void)
{
    console_init();
    pump_init();

    /* quiet-time checks: no interrupts yet */
    pump_start(3u);
    for (int i = 0; i < 5; i++) {
        pump_poll();
    }
    if (pump_running() || pump_stats()->steps != 3u || pump_stats()->doses_completed != 1u) {
        console_puts("FAIL: a dose of 3 steps did not run to completion\n");
        return 2;
    }
    pump_start(100u);
    pump_isr_stop_button();
    pump_poll();
    if (pump_running() || pump_stats()->stops_handled != 1u) {
        console_puts("FAIL: STOP did not stop the pump\n");
        return 2;
    }

    pump_init();
    systick_start(1000u);
    uint32_t polls = 0u;
    while (s_stop.raised < REQUESTS || s_occl.raised < REQUESTS ||
           pump_stats()->stops_handled + s_stop.lost < REQUESTS ||
           pump_stats()->occlusions_handled + s_occl.lost < REQUESTS) {
        if (!pump_running()) {
            pump_start(100000u);
        }
        pump_poll();
        if (++polls > 20000000u) {
            console_puts("FAIL: test did not finish\n");
            return 3;
        }
    }
    systick_stop();

    line("stop     ", s_stop.raised, pump_stats()->stops_handled, s_stop.lost);
    line("occlusion", s_occl.raised, pump_stats()->occlusions_handled, s_occl.lost);
    if (s_stop.lost != 0u || s_occl.lost != 0u) {
        console_puts("FAIL: requests were lost\n");
        return 1;
    }
    console_puts("all checks passed\n");
    return 0;
}
