/* solutions/ex12_sections.c - exercise 12: where each kind of object ends up.
 * Compiled to an object file only (it has no main); inspect it with nm and size.
 */
#include <stdint.h>

uint32_t a;                              /* zero-initialised, external  -> .bss    (B) */
uint32_t b = 0;                          /* explicit zero is still zero -> .bss    (B) */
uint32_t c = 7;                          /* non-zero initial value      -> .data   (D) */
static uint32_t d[256];                  /* zero, internal linkage      -> .bss    (b) */
const uint32_t e = 9;                    /* read-only, external         -> .rodata (R) */
static const uint8_t f[64] = {1};        /* read-only, internal         -> .rodata (r) */
uint32_t g[1024] = {1};                  /* ONE non-zero element: all 4096 bytes -> .data */

void fn(void)
{
    static uint16_t h = 3;               /* static local, non-zero      -> .data   (d) */
    uint32_t i = 5;                      /* automatic: stack or register, no symbol */

    h += (uint16_t)i;
    d[0] = (uint32_t)h + f[0];
}
