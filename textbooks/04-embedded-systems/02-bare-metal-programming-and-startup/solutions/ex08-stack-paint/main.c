/* main.c - SOLUTION to exercise 8: use a known amount of stack and watch the high-water mark. */
#include <stdint.h>
#include "uart_console.h"
#include "stack_check.h"

/* Each level keeps a 64-byte buffer alive across the recursive call, so depth d costs at least
 * 64 * d bytes of stack. noinline and the volatile accesses stop the compiler from turning the
 * recursion into a loop or dropping the buffer. */
__attribute__((noinline)) static uint32_t burn(uint32_t depth)
{
    volatile uint8_t pad[64];
    pad[0] = (uint8_t)depth;
    pad[63] = (uint8_t)(depth + 1u);
    uint32_t below = (depth > 1u) ? burn(depth - 1u) : 0u;
    return below + pad[0] + pad[63];
}

static void report(const char *label, uint32_t used)
{
    console_puts(label);
    console_put_u32(used);
    console_puts(" of ");
    console_put_u32(stack_size());
    console_puts(" bytes\n");
}

int main(void)
{
    int failures = 0;

    console_init();
    uint32_t before = stack_high_water();
    report("high water at start of main : ", before);

    (void)burn(10u);
    uint32_t after = stack_high_water();
    report("high water after burn(10)   : ", after);

    (void)burn(3u);                          /* shallower: the mark must not move */
    uint32_t again = stack_high_water();
    report("high water after burn(3)    : ", again);

    if (before == 0u || before > 256u)  { console_puts("FAIL: implausible initial use\n"); failures++; }
    if (after < before + 640u)          { console_puts("FAIL: burn(10) used less than 640 bytes\n"); failures++; }
    if (after >= stack_size())          { console_puts("FAIL: stack region exhausted\n"); failures++; }
    if (again != after)                 { console_puts("FAIL: high-water mark moved\n"); failures++; }

    console_puts(failures == 0 ? "PASS\n" : "FAIL\n");
    return failures;
}
