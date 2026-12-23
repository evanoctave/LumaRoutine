/*
 * static_local.c - what `static` inside a function really does.
 *
 * A static local has static storage duration and block scope: one object for the whole
 * program, initialised before main() starts (never "on first call" in C), but nameable only
 * inside its function.
 *
 * Build and run:   make && ./static_local
 */
#include <stdio.h>
#include <string.h>

static unsigned next_id(void)
{
    static unsigned id = 100; /* the initialiser is applied ONCE, at program load */

    return id++;
}

static unsigned not_a_counter(void)
{
    unsigned id = 100; /* automatic: re-created and re-initialised on every call */

    return id++;
}

/* Returns a pointer that stays valid (the buffer has static duration), but every caller
 * shares the same 16 bytes. Compare with bug_dangling.c, where the pointer is invalid. */
static const char *format_shared(int value)
{
    static char buffer[16];

    snprintf(buffer, sizeof buffer, "<%d>", value);
    return buffer;
}

/* The reentrant design: the caller owns the storage and therefore decides its lifetime. */
static const char *format_into(char *out, size_t capacity, int value)
{
    snprintf(out, capacity, "<%d>", value);
    return out;
}

int main(void)
{
    const char *a;
    const char *b;
    char mine_a[16];
    char mine_b[16];
    int call;

    /* Called in separate statements on purpose: the order in which the arguments of one
     * printf call are evaluated is unspecified, and gcc and clang really do differ. */
    for (call = 1; call <= 3; call++) {
        printf("call %d: next_id() = %u, not_a_counter() = %u\n", call, next_id(),
               not_a_counter());
    }

    a = format_shared(1);
    b = format_shared(2);
    printf("format_shared: a=\"%s\" b=\"%s\" same buffer: %s\n", a, b, a == b ? "yes" : "no");

    a = format_into(mine_a, sizeof mine_a, 1);
    b = format_into(mine_b, sizeof mine_b, 2);
    printf("format_into:   a=\"%s\" b=\"%s\" same buffer: %s\n", a, b, a == b ? "yes" : "no");
    return (strcmp(mine_a, "<1>") == 0 && strcmp(mine_b, "<2>") == 0) ? 0 : 1;
}
