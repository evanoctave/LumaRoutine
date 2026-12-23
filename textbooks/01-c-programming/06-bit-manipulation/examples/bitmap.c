#include "bitmap.h"
#include "bittricks.h"

static uint32_t bit_of(size_t i)
{
    return UINT32_C(1) << (i % 32u);
}

void bitmap_init(bitmap *bm, uint32_t *storage, size_t nbits)
{
    bm->words = storage;
    bm->nbits = nbits;
    for (size_t w = 0; w < BITMAP_WORDS(nbits); w++) {
        storage[w] = 0u;
    }
}

bool bitmap_test(const bitmap *bm, size_t i)
{
    return i < bm->nbits && (bm->words[i / 32u] & bit_of(i)) != 0u;
}

bool bitmap_alloc(bitmap *bm, size_t *index)
{
    for (size_t w = 0; w < BITMAP_WORDS(bm->nbits); w++) {
        uint32_t free_bits = ~bm->words[w];
        if (free_bits == 0u) {
            continue;                       /* 32 items skipped at once */
        }
        size_t i = w * 32u + ctz32(free_bits);
        if (i >= bm->nbits) {
            return false;                   /* only padding bits are left */
        }
        bm->words[w] |= bit_of(i);
        *index = i;
        return true;
    }
    return false;
}

bool bitmap_free(bitmap *bm, size_t i)
{
    if (!bitmap_test(bm, i)) {
        return false;                       /* double free or bad index */
    }
    bm->words[i / 32u] &= ~bit_of(i);
    return true;
}

size_t bitmap_used(const bitmap *bm)
{
    size_t n = 0;
    for (size_t w = 0; w < BITMAP_WORDS(bm->nbits); w++) {
        n += popcount32(bm->words[w]);
    }
    return n;
}
