/* A morning on the dosing line, compressed: scheduled doses, a service technician who asks
 * for the report, more doses. */
#include "board.h"
#include "events.h"
#include "pump.h"
#include "report.h"
#include "uart_console.h"

#define STEPS_PER_ML 1600u

static void say_dose(uint32_t time_s, uint16_t volume_x10, const char *tag)
{
    uint32_t steps = pump_dose(time_s, volume_x10, tag);
    console_puts("dose ");
    console_put_u32(volume_x10 / 10u);
    console_puts(".");
    console_put_u32(volume_x10 % 10u);
    console_puts(" ml -> ");
    console_put_u32(steps);
    console_puts(" steps\n");
}

int main(void)
{
    board_init();
    events_clear();
    pump_init(STEPS_PER_ML);
    events_add(EVENT_BOOT, 0u, 0u, 0u, "boot");

    for (uint32_t i = 0; i < 40u; i++) {
        (void)pump_dose(60u * (i + 1u), (uint16_t)(5u + i % 4u), "B-1042");
    }
    say_dose(2460u, 20u, "B-1043");
    say_dose(2520u, 5u, "B-1043");

    console_puts("> R\n");
    report_send(2580u);

    say_dose(2640u, 20u, "B-1043");
    say_dose(2700u, 5u, "B-1043");
    return 0;
}
