#ifndef BITMAP_H
#define BITMAP_H
/* Fixed-capacity allocation map: bit i set means item i is in use. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BITMAP_WORDS(nbits) (((nbits) + 31u) / 32u)

typedef struct {
    uint32_t *words;   /* caller-owned, BITMAP_WORDS(nbits) elements */
    size_t nbits;
} bitmap;

void bitmap_init(bitmap *bm, uint32_t *storage, size_t nbits);
bool bitmap_test(const bitmap *bm, size_t i);
/** Claim the lowest free index. False when full. */
bool bitmap_alloc(bitmap *bm, size_t *index);
/** Release an index. False if out of range or already free. */
bool bitmap_free(bitmap *bm, size_t i);
size_t bitmap_used(const bitmap *bm);

#endif
