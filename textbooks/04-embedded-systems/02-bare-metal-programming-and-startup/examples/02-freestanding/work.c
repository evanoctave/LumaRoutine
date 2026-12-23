/* work.c - ordinary-looking C that needs library code the programmer never called.
 *
 * It is a separate translation unit so that the compiler cannot see the callers' constants and
 * fold the work away: what `make calls` lists is what this code really requires.
 */
#include "work.h"

struct sample g_last;

/* Structure assignment. 256 bytes are too many to move with inline load/store pairs, so GCC
 * emits a call to memcpy - with -ffreestanding and -fno-builtin too. */
void record(const struct sample *s)
{
    g_last = *s;
}

/* Initialising an aggregate. "Set these 256 bytes to zero" is a call to memset. */
void make_blank(struct sample *out, uint32_t id)
{
    struct sample blank = { 0 };
    blank.id = id;
    *out = blank;
}

/* The Cortex-M4 has a 32-bit divide instruction (UDIV) but no 64-bit one: this is a call to
 * __aeabi_uldivmod, a function in libgcc. */
uint32_t average_ns(uint64_t total_ns, uint32_t count)
{
    return (uint32_t)(total_ns / count);
}

/* -mfloat-abi=soft : call to __aeabi_fmul (libgcc); works on any Cortex-M.
 * -mfloat-abi=hard : one VMUL.F32 instruction - which faults unless the FPU has been enabled. */
float scale(float x)
{
    return x * 1.5f;
}
