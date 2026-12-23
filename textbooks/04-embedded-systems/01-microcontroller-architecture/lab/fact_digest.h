/* Lab 4.01 - digest used by test_facts.c to check an answer without storing it. Do not edit. */
#ifndef TB401_LAB_FACT_DIGEST_H
#define TB401_LAB_FACT_DIGEST_H

#include <stdint.h>

/* FNV-1a (32 bit) over a fixed salt, the fact number and the four value bytes, least
 * significant first. Byte-wise on purpose: the result is the same on any host endianness. */
static inline uint32_t fact_digest(unsigned number, uint32_t value)
{
    static const unsigned char salt[] = { 't', 'b', '-', '4', '-', '0', '1' };
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < sizeof salt; i++) {
        h = (h ^ salt[i]) * 16777619u;
    }
    h = (h ^ (number & 0xFFu)) * 16777619u;
    for (unsigned i = 0; i < 4u; i++) {
        h = (h ^ ((value >> (8u * i)) & 0xFFu)) * 16777619u;
    }
    return h;
}

#endif /* TB401_LAB_FACT_DIGEST_H */
