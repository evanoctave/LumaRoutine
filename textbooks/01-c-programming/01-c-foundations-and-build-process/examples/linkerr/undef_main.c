/* examples/linkerr/undef_main.c - DELIBERATELY INCOMPLETE. Built only by "make link-errors".
 *
 * Purpose: produce an "undefined reference" LINK error. The file compiles cleanly, because
 * the declaration below is all the compiler needs to type-check and emit the call. Nobody
 * ever defines crc8_update, so the linker has nothing to resolve the symbol to.
 */
#include <stdint.h>
#include <stdio.h>

uint8_t crc8_update(uint8_t crc, uint8_t byte); /* declared, never defined */

int main(void)
{
    printf("%u\n", (unsigned)crc8_update(0u, 0x31u));
    return 0;
}
