/*
 * storage_map.c - print the address of one object from every storage class, so each address
 * can be matched against the section table of the executable (size, nm, objdump -h) and
 * against the live address space (/proc/self/maps on Linux, vmmap on macOS).
 *
 * Build and run:   make && ./storage_map
 *
 * Addresses change from run to run on a desktop OS (address-space layout randomisation).
 * What does not change is which objects are neighbours: that grouping is the memory model.
 *
 * Portability notes
 *  - Pointers are converted to uintptr_t for printing and for comparing objects that are
 *    not part of the same array. Comparing unrelated pointers with < is undefined behaviour;
 *    comparing the integers is merely implementation-defined, and fine on a flat address
 *    space.
 *  - /proc/self/maps exists only on Linux. fopen() simply fails elsewhere and the program
 *    says what to use instead.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "storage_other.h"

/* ---- static storage duration: one instance, alive for the whole run ------------------- */
int g_initialized = 42;                    /* non-zero initialiser      -> .data           */
int g_zeroed;                              /* no initialiser (zero)     -> .bss            */
static int s_file_counter = 7;             /* internal linkage          -> .data           */
static uint8_t s_big_buffer[64 * 1024];    /* 64 KiB of zeros           -> .bss            */
const int k_limit = 1000;                  /* const, static duration    -> .rodata         */
static const char k_banner[] = "storage map";            /* const array -> .rodata         */
static const char *s_message = "chars in .rodata";       /* the POINTER -> .data           */

/* ---- thread storage duration: one instance per thread --------------------------------- */
static _Thread_local int t_per_thread = 5; /* initial image in .tdata, live copy in TLS    */

static void show(const char *what, uintptr_t address, const char *where)
{
    printf("  %-34s 0x%012" PRIxPTR "  %s\n", what, address, where);
}

/* Each call gets a fresh frame. `parent` is the address of the caller's local, so the sign
 * of the difference is the direction in which the stack grows. */
static void nested(int depth, uintptr_t parent)
{
    volatile int local = depth; /* volatile: keep it in memory, not in a register */
    uintptr_t here = (uintptr_t)&local;
    char label[40];

    snprintf(label, sizeof label, "local in nested(), depth %d", depth);
    show(label, here, here < parent ? "stack (below its caller)" : "stack (above its caller)");
    if (depth < 3) {
        nested(depth + 1, here);
    }
}

static unsigned next_ticket(void)
{
    static unsigned ticket = 1; /* static duration, no linkage, block scope -> .data */

    show("static local `ticket`", (uintptr_t)&ticket, ".data");
    return ticket++;
}

static void print_live_map(void)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    char line[512];

    if (maps == NULL) {
        puts("\n/proc/self/maps is not available here (not Linux).");
        puts("On macOS run: vmmap <pid>   or inspect the file with: otool -l ./storage_map");
        return;
    }
    puts("\n/proc/self/maps (start-end perms offset dev inode path):");
    while (fgets(line, sizeof line, maps) != NULL) {
        fputs(line, stdout);
    }
    fclose(maps);
}

int main(void)
{
    int local_in_main = 1;                 /* automatic duration        -> stack           */
    char local_array[] = "copied to stack"; /* array initialised FROM a literal -> stack   */
    int *small_block = malloc(64);         /* allocated duration        -> heap            */
    void *large_block = malloc(8u * 1024u * 1024u); /* big request: allocator may use mmap */
    unsigned first_ticket;

    if (small_block == NULL || large_block == NULL) {
        fputs("malloc failed\n", stderr);
        free(small_block);
        free(large_block);
        return EXIT_FAILURE;
    }
    *small_block = 0;

    puts("code and constants (read-only, from the executable file):");
    show("function main", (uintptr_t)main, ".text");
    show("function nested", (uintptr_t)nested, ".text");
    show("const int k_limit", (uintptr_t)&k_limit, ".rodata");
    show("const char k_banner[]", (uintptr_t)k_banner, ".rodata");
    show("string literal *s_message", (uintptr_t)s_message, ".rodata");

    puts("\nstatic storage (writable, lives for the whole run):");
    show("int g_initialized = 42", (uintptr_t)&g_initialized, ".data");
    show("s_file_counter in storage_map.c", (uintptr_t)&s_file_counter, ".data");
    show("s_file_counter in storage_other.c", other_counter_address(), ".data");
    show("pointer object s_message", (uintptr_t)&s_message, ".data");
    first_ticket = next_ticket();
    show("int g_zeroed", (uintptr_t)&g_zeroed, ".bss");
    show("s_big_buffer[0]", (uintptr_t)&s_big_buffer[0], ".bss");
    show("s_big_buffer[65535]", (uintptr_t)&s_big_buffer[sizeof s_big_buffer - 1], ".bss");

    puts("\nallocated storage (lives from malloc to free):");
    show("malloc(64)", (uintptr_t)small_block, "heap");
    show("malloc(8 MiB)", (uintptr_t)large_block, "heap or its own mapping");

    puts("\nthread storage (one copy per thread):");
    show("_Thread_local t_per_thread", (uintptr_t)&t_per_thread, "TLS block of this thread");

    puts("\nautomatic storage (lives until its block exits):");
    show("local_in_main", (uintptr_t)&local_in_main, "stack");
    show("local_array (a copy of a literal)", (uintptr_t)local_array, "stack");
    nested(1, (uintptr_t)&local_in_main);

    puts("\nchecks:");
    printf("  both translation units see one g_initialized: %s\n",
           other_view_of_global() == (uintptr_t)&g_initialized ? "yes" : "NO");
    printf("  the two s_file_counter objects are distinct:  %s\n",
           other_counter_address() != (uintptr_t)&s_file_counter ? "yes" : "NO");
    printf("  .bss really was zeroed before main:           %s\n",
           (g_zeroed == 0 && s_big_buffer[0] == 0 && s_big_buffer[sizeof s_big_buffer - 1] == 0)
               ? "yes" : "NO");
    printf("  k_banner = \"%s\", k_limit = %d, t_per_thread = %d, ticket = %u\n",
           k_banner, k_limit, t_per_thread, first_ticket);

    print_live_map();

    free(large_block);
    free(small_block);
    return EXIT_SUCCESS;
}
