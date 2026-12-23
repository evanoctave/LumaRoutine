/*
 * storage_other.c - the second translation unit of the storage_map example.
 *
 * It defines its own `s_file_counter`. Because both definitions are `static` at file scope
 * (internal linkage), the linker never sees the two names as the same symbol: there are two
 * objects, at two addresses, each visible only inside its own .c file.
 */
#include "storage_other.h"

static int s_file_counter = 100; /* static duration, internal linkage -> .data */

uintptr_t other_counter_address(void)
{
    return (uintptr_t)&s_file_counter;
}

uintptr_t other_view_of_global(void)
{
    return (uintptr_t)&g_initialized;
}
