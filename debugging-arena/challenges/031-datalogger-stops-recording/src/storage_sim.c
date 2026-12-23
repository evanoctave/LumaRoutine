/* Simulated SD-card block writer (see include/storage.h). */
#include "storage.h"

#include <stdio.h>

void storage_sim_init(storage_sim_t *card, unsigned busy_at)
{
    card->busy_at = busy_at;
    card->attempts = 0u;
    card->blocks_stored = 0u;
    card->bytes_stored = 0u;
}

int storage_sim_write(void *ctx, const uint8_t *block, size_t len)
{
    storage_sim_t *card = ctx;

    (void)block;
    card->attempts++;
    if (card->attempts == card->busy_at) {
        printf("storage: write of block %u failed (card busy) - block kept for retry\n",
               card->blocks_stored + 1u);
        return -1;
    }
    card->blocks_stored++;
    card->bytes_stored += len;
    return 0;
}
