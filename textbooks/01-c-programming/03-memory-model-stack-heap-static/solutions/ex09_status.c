/*
 * ex09_status.c - the only file that can name the module's state.
 *
 * `static` at file scope gives the objects internal linkage: they still have static
 * storage duration (they live in .data/.bss exactly as the old globals did, so the RAM
 * cost is unchanged), but the linker exports no symbol for them. Every write goes through
 * a function that can enforce the invariants.
 *
 * Concurrency note: on a single-core MCU where status_tick() runs in an interrupt and the
 * getters run in the main loop, reading a 32-bit counter is atomic on a 32-bit CPU, but
 * the level + message pair is not. A real module would mask the interrupt around the
 * update and the copy (see tb-4-05); the interface would not change, and that is the
 * benefit of having one.
 */
#include <string.h>

#include "ex09_status.h"

static uint32_t s_uptime_ms;              /* .bss */
static status_level_t s_level;            /* .bss: STATUS_OK is 0 on purpose */
static char s_message[STATUS_MSG_MAX];    /* .bss */

void status_reset(void)
{
    s_uptime_ms = 0;
    s_level = STATUS_OK;
    s_message[0] = '\0';
}

void status_tick(void)
{
    s_uptime_ms++;
}

uint32_t status_uptime_ms(void)
{
    return s_uptime_ms;
}

bool status_report(status_level_t level, const char *message)
{
    size_t length;

    if (message == NULL || (level != STATUS_OK && level != STATUS_WARN && level != STATUS_FAULT)) {
        return false;
    }
    if (level > s_level) { /* escalate only: keep the first message of the worst level */
        length = strlen(message);
        if (length > STATUS_MSG_MAX - 1u) {
            length = STATUS_MSG_MAX - 1u;
        }
        memcpy(s_message, message, length);
        s_message[length] = '\0';
        s_level = level;
    }
    return true;
}

status_level_t status_level(void)
{
    return s_level;
}

size_t status_message(char *out, size_t capacity)
{
    size_t length;

    if (out == NULL || capacity == 0) {
        return 0;
    }
    length = strlen(s_message);
    if (length > capacity - 1u) {
        length = capacity - 1u;
    }
    memcpy(out, s_message, length);
    out[length] = '\0';
    return length;
}
