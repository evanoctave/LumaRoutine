/*
 * bug_strcpy_overflow.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: strcpy copies until it finds a NUL in the SOURCE; it has no idea how large the
 * destination is. A 19-character name does not fit in a 16-byte field.
 * Expected AddressSanitizer report: global-buffer-overflow, WRITE of size 20, inside
 * the strcpy interceptor.
 */
#include <stdio.h>
#include <string.h>

static char device_name[16];
static int  boot_count = 3; /* whatever the linker places after device_name gets hit */

static void set_name(const char *name)
{
    strcpy(device_name, name); /* BUG: no bound on the copy */
}

int main(int argc, char **argv)
{
    const char *name = (argc > 1) ? argv[1] : "bench-supply-rack-B";

    set_name(name);
    printf("name=%s boot_count=%d\n", device_name, boot_count);
    return 0;
}
