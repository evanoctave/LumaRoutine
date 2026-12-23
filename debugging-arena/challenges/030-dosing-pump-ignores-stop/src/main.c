/* Bench demo: a simulated operator presses STOP at irregular moments while the pump doses.
 * SysTick stands in for the button's EXTI interrupt. */
#include "pump.h"
#include "systick.h"
#include "uart_console.h"

#define PRESSES 200u
#define PATIENCE 40u                /* ticks the operator watches before pressing again */

static volatile uint32_t s_presses, s_ignored;
static uint32_t s_waiting, s_rand = 0x2463u;

void SysTick_Handler(void);
void SysTick_Handler(void)
{
    s_rand = s_rand * 1103515245u + 12345u;
    SYST_RVR = 300u + ((s_rand >> 16) % 900u);

    bool answered = pump_stats()->stops_handled + s_ignored == s_presses;
    if (!answered && ++s_waiting < PATIENCE) {
        return;
    }
    if (!answered) {
        s_ignored++;                /* the motor kept running */
    }
    if (s_presses < PRESSES) {
        s_presses++;
        s_waiting = 0u;
        pump_isr_stop_button();
    }
}

int main(void)
{
    console_init();
    console_puts("dosing pump bench demo\n");
    pump_init();
    systick_start(1000u);

    uint32_t reported = 0u;
    while (pump_stats()->stops_handled + s_ignored < PRESSES) {
        if (!pump_running()) {
            pump_start(100000u);
        }
        pump_poll();
        if (s_ignored != reported) {
            reported = s_ignored;
            if (reported <= 5u) {
                console_puts("STOP press ");
                console_put_u32(s_presses - 1u);
                console_puts(" ignored: motor kept running\n");
            }
        }
    }
    systick_stop();

    console_puts("presses ");
    console_put_u32(s_presses);
    console_puts(", acted on ");
    console_put_u32(pump_stats()->stops_handled);
    console_puts(", ignored ");
    console_put_u32(s_ignored);
    console_puts("\n");
    return s_ignored == 0u ? 0 : 1;
}
