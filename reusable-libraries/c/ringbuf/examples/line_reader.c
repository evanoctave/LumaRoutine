/*
 * Example: receive bytes in an "interrupt handler", assemble text lines in the main loop.
 *
 * This is the classic use of a ring buffer in firmware. The interrupt handler must return within
 * microseconds, so it only stores the byte; the slow work (finding line ends, acting on
 * commands) happens later in the main loop. Here the interrupt is simulated by an ordinary
 * function call - on a microcontroller on_uart_rx_byte() would be called from the UART receive
 * interrupt with the byte read from the data register.
 *
 * Roles: on_uart_rx_byte() is the only producer, poll_lines() the only consumer, so on a
 * single-core target no interrupt masking is needed around either of them.
 *
 * Build and run:  make && ./build/ringbuf_line_reader
 */
#include <stdio.h>
#include <string.h>

#include "eos/ringbuf.h"

static uint8_t rx_storage[32]; /* power of two; all 32 bytes are usable */
static eos_ringbuf_t rx_ring;
static unsigned rx_overruns;   /* bytes dropped because the main loop fell behind */

/* Producer side. Would run in interrupt context. */
static void on_uart_rx_byte(uint8_t byte)
{
    if (eos_ringbuf_put(&rx_ring, byte) != EOS_OK) {
        rx_overruns++; /* never block or retry in an interrupt handler: count and move on */
    }
}

/* Consumer side. Called from the main loop whenever it has time. */
static void poll_lines(void)
{
    static char line[48];
    static size_t length;
    uint8_t byte;

    while (eos_ringbuf_get(&rx_ring, &byte) == EOS_OK) {
        if (byte == '\n') {
            line[length] = '\0';
            printf("  line: \"%s\"\n", line);
            length = 0;
        } else if (length < sizeof line - 1u) {
            line[length++] = (char)byte;
        }
        /* else: line too long for this demo, drop the excess characters */
    }
}

/* Deliver a burst of bytes the way a busy UART would: all of them before the main loop runs. */
static void simulate_burst(const char *text)
{
    printf("burst of %zu bytes\n", strlen(text));
    for (const char *p = text; *p != '\0'; p++) {
        on_uart_rx_byte((uint8_t)*p);
    }
}

int main(void)
{
    if (eos_ringbuf_init(&rx_ring, rx_storage, sizeof rx_storage) != EOS_OK) {
        return 1;
    }

    simulate_burst("led on\nled ");  /* a line and a half */
    poll_lines();
    simulate_burst("off\nstatus\n"); /* completes the half line */
    poll_lines();

    /* 44 bytes arrive before the main loop gets a turn: 32 fit, 12 are lost and counted. The
     * newline was among the lost bytes, so the main loop sees an unfinished line ... */
    simulate_burst("this burst is longer than the ring buffer..\n");
    poll_lines();
    /* ... which is completed by whatever arrives next. Losing bytes corrupts framing: that is
     * why the overrun counter matters and why the buffer must be sized for the worst burst. */
    simulate_burst("\n");
    poll_lines();
    printf("bytes still buffered: %zu, overruns: %u\n", eos_ringbuf_used(&rx_ring), rx_overruns);
    return 0;
}
