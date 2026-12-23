/**
 * @file log_demo.c
 * @brief eos_log in a host program: a stderr sink with optional ANSI colour, module levels, a
 *        hexdump and deferred mode. Run it with:  make && ./build/log_demo
 */
#define _POSIX_C_SOURCE 200809L /* isatty, fileno */

#include <stdbool.h>
#include <stdio.h>
#include <unistd.h>

#include "eos/log.h"

struct console {
    FILE *stream;
    bool colour; /* decided once: is the stream a terminal? */
};

/* The whole sink: render the record as one line, colour it by severity, write it. */
static void console_sink(const eos_log_record_t *rec, void *ctx)
{
    static const char *const colour[] = {"\033[2m",  "\033[36m", "\033[32m",
                                         "\033[33m", "\033[31m", "\033[1;31m"};
    const struct console *con = ctx;
    char line[EOS_LOG_MSG_MAX + 64];
    (void)eos_log_format_line(rec, line, sizeof line);
    if (con->colour) {
        fprintf(con->stream, "%s%s\033[0m\n", colour[rec->level], line);
    } else {
        fprintf(con->stream, "%s\n", line);
    }
}

/* Stands in for a millisecond tick counter: here, the number of records so far. */
static uint32_t fake_ms(void *ctx)
{
    uint32_t *ticks = ctx;
    return (*ticks)++;
}

int main(void)
{
    struct console con = {stderr, isatty(fileno(stderr)) != 0};
    uint32_t ticks = 0;
    eos_log_t *log = eos_log_default();

    if (eos_log_set_clock(log, fake_ms, &ticks) != EOS_OK ||
        eos_log_add_sink(log, console_sink, &con, EOS_LOG_LEVEL_TRACE) != EOS_OK ||
        eos_log_set_level(log, EOS_LOG_LEVEL_INFO) != EOS_OK ||
        eos_log_set_module_level(log, "spi", EOS_LOG_LEVEL_TRACE) != EOS_OK) {
        return 1;
    }

    EOS_LOG_INFO("main", "boot, build %d", 42);
    EOS_LOG_DEBUG("main", "hidden: below the global level");
    EOS_LOG_DEBUG("spi", "shown: this module has its own level");
    EOS_LOG_WARN("net", "retry %u of %u", 2u, 3u);
    EOS_LOG_ERROR("fs", "a message that is too long for one record is cut: %0200d", 0);

    const unsigned char frame[] = {0x7E, 0x01, 0x00, 0x04, 'p', 'i', 'n', 'g', 0x1D, 0x0F, 0x7E,
                                   0x7E, 0x02, 0x00, 0x04, 'p', 'o', 'n', 'g', 0x9A, 0x33, 0x7E};
    eos_log_hexdump(log, EOS_LOG_LEVEL_INFO, "uart", frame, sizeof frame);

    /* Deferred mode: the calls only fill the ring; the "main loop" does the slow output. */
    static eos_log_record_t ring[4];
    if (eos_log_set_deferred(log, ring, EOS_ARRAY_LEN(ring)) != EOS_OK) {
        return 1;
    }
    for (int i = 0; i < 6; i++) { /* 6 records into 4 slots: 2 are dropped and reported */
        EOS_LOG_INFO("isr", "edge %d", i);
    }
    printf("%zu records waiting; flushing\n", eos_log_pending(log));
    fflush(stdout);
    (void)eos_log_flush(log, EOS_LOG_FLUSH_ALL);
    return 0;
}
