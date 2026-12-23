/* loop_idiom.c - the .bss-clearing loop of every startup file, on its own.
 *
 * `make demo-loop-idiom` compiles it twice at -O2 and shows what the loop became:
 *   with    -ffreestanding : a loop (GCC 13 leaves it alone, because -ffreestanding implies
 *                            -fno-builtin and the compiler may not assume memset exists)
 *   without -ffreestanding : a branch to memset (-ftree-loop-distribute-patterns, on at -O2)
 * A memset() written in C and compiled the second way calls itself for ever.
 */
#include <stdint.h>

void clear_words(uint32_t *p, const uint32_t *end)
{
    while (p < end) {
        *p++ = 0u;
    }
}
