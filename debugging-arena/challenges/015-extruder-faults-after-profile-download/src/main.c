/* Extruder controller firmware. The serial link is simulated by replaying the byte stream
 * recorded from the host PC, so that the whole scenario runs under QEMU without a board. */
#include <stddef.h>
#include <stdint.h>

#include "heater.h"
#include "params.h"
#include "protocol.h"
#include "session.h"
#include "uart_console.h"

#define TICKS_BEFORE_HOST   120u
#define TICKS_AFTER_HOST    600u

static void put_tenths(int16_t v)
{
    console_put_u32((uint32_t)(v / 10));
    console_putc('.');
    console_put_u32((uint32_t)(v % 10));
}

static void report(const heater_status_t *st)
{
    console_puts("t=");
    console_put_u32(st->tick);
    console_puts(" step=");
    console_put_u32(st->step);
    console_puts(" set=");
    put_tenths(st->setpoint);
    console_puts(" temp=");
    put_tenths(st->temperature);
    console_puts(" duty=");
    console_put_u32(st->duty);
    console_puts("\n");
}

static const char *result_name(proto_result_t r)
{
    static const char *const names[] = {
        "pending", "ACK", "NAK checksum", "NAK format", "NAK range", "NAK value"
    };
    return names[r];
}

int main(void)
{
    console_init();
    params_init();
    protocol_init();
    heater_init(report);

    console_puts("extruder controller ready\n");
    for (unsigned i = 0; i < TICKS_BEFORE_HOST; i++) {
        heater_tick();
    }

    unsigned frame = 0;
    for (size_t i = 0; i < sizeof k_session; i++) {
        proto_result_t r = protocol_feed(k_session[i]);
        if (r != PROTO_PENDING) {
            console_puts("host frame ");
            console_put_u32(++frame);
            console_puts(": ");
            console_puts(result_name(r));
            console_puts("\n");
        }
    }

    for (unsigned i = 0; i < TICKS_AFTER_HOST; i++) {
        heater_tick();
    }
    console_puts("run complete\n");
    return 0;
}
