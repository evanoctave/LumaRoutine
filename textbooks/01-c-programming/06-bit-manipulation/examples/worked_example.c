/* Worked example: register fields and a buffer-pool allocation map. */
#include <inttypes.h>
#include <stdio.h>

#include "bitmap.h"
#include "fieldlib.h"

/* 32 bits, most significant first, one space between nibbles. */
static void print_word(const char *label, uint32_t v)
{
    printf("%-10s 0x%08" PRIX32 "  ", label, v);
    for (int bit = 31; bit >= 0; bit--) {
        putchar((v >> bit) & 1u ? '1' : '0');
        if (bit % 4 == 0 && bit != 0) {
            putchar(' ');
        }
    }
    putchar('\n');
}

int main(void)
{
    /* A variable standing in for GPIOA->MODER; 0xA8000000 is its reset
     * value in RM0390. Each pin owns two bits: 00 in, 01 out, 10 AF. */
    uint32_t moder = 0xA8000000u;
    const bf_field pa5 = {10u, 2u};
    const bf_field pa13 = {26u, 2u};

    print_word("reset", moder);
    print_word("PA5 mask", bf_mask(pa5));
    if (!bf_set(&moder, pa5, 1u)) {
        return 1;
    }
    print_word("PA5=out", moder);
    printf("PA13 mode = %" PRIu32 " (2 = alternate function)\n",
           bf_get(moder, pa13));
    printf("bf_set(PA5, 4) accepted? %s\n",
           bf_set(&moder, pa5, 4u) ? "yes" : "no");
    print_word("after", moder);

    enum { NBUF = 40 };
    uint32_t storage[BITMAP_WORDS(NBUF)];
    bitmap pool;
    bitmap_init(&pool, storage, NBUF);

    size_t id = 0;
    for (int i = 0; i < 35; i++) {
        if (!bitmap_alloc(&pool, &id)) {
            return 1;
        }
    }
    printf("\nallocated 35: last id %zu, used %zu\n", id, bitmap_used(&pool));
    print_word("word[0]", storage[0]);
    print_word("word[1]", storage[1]);

    printf("free(7)  -> %d\n", bitmap_free(&pool, 7));
    printf("free(7)  -> %d  (double free refused)\n", bitmap_free(&pool, 7));
    printf("free(99) -> %d  (out of range)\n", bitmap_free(&pool, 99));
    if (bitmap_alloc(&pool, &id)) {
        printf("alloc    -> %zu  (lowest free index is reused)\n", id);
    }
    int extra = 0;
    while (bitmap_alloc(&pool, &id)) {
        extra++;
    }
    printf("allocated %d more, then full; used %zu of %d\n",
           extra, bitmap_used(&pool), NBUF);
    print_word("word[1]", storage[1]);
    return 0;
}
