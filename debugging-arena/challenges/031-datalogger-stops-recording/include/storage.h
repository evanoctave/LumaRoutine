/**
 * @file storage.h
 * @brief Stand-in for the logger's SD-card block writer.
 *
 * The real product writes blocks to a FAT file on an SD card. For work on the host the card
 * is replaced by this simulation, which counts what it is given and can be told to report
 * "card busy" on chosen write attempts - the transient error the field units see now and
 * then when the card does internal housekeeping.
 */
#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned busy_at;        /**< 1-based write attempt that reports busy (0 = never)   */
    unsigned attempts;       /**< write attempts so far                                 */
    unsigned blocks_stored;  /**< attempts that succeeded                               */
    size_t   bytes_stored;
} storage_sim_t;

/** @param busy_at  which write attempt fails once with "card busy" (0 = none). */
void storage_sim_init(storage_sim_t *card, unsigned busy_at);

/** Block writer with the signature reclog expects for its sink. ctx is a storage_sim_t*. */
int storage_sim_write(void *ctx, const uint8_t *block, size_t len);

#endif /* STORAGE_H */
