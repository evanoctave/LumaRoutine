/**
 * @file segstore.h
 * @brief RAM index of the log segments a field data logger keeps on its SD card.
 *
 * The logger writes samples into numbered segment files. This module does not touch the
 * card; it keeps one small record per segment (time span, size, label, "pinned" flag) so the
 * firmware can answer "what do we have?" and decide what to delete without scanning the
 * file system. Records are kept oldest first.
 *
 * All memory comes from the project heap in kit/mem.h.
 */
#ifndef SEGSTORE_H
#define SEGSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Public description of one segment. */
struct seg_info {
    uint32_t    id;        /**< Segment number; strictly increasing in insertion order. */
    uint32_t    first_ts;  /**< Timestamp of the first sample (seconds since epoch).    */
    uint32_t    last_ts;   /**< Timestamp of the last sample.                           */
    uint32_t    bytes;     /**< Size of the segment file.                               */
    bool        pinned;    /**< Pinned segments are never deleted automatically.        */
    const char *label;     /**< Free-form tag such as "boot" or "alarm"; may be NULL.   */
};

struct segstore;   /* opaque */

/** Create an empty index. Returns NULL when out of memory. */
struct segstore *segstore_create(void);

/** Destroy the index and every record in it. NULL is ignored. */
void segstore_destroy(struct segstore *st);

/**
 * Append a record. The label string is copied.
 * @return 0 on success, -1 if @p info is invalid (id not greater than the newest id,
 *         last_ts < first_ts) or memory ran out. On failure the index is unchanged.
 */
int segstore_add(struct segstore *st, const struct seg_info *info);

/**
 * Look a segment up by id.
 * @param[out] out  Filled on success; `out->label` points into the index and stays valid
 *                  until that segment is removed. May be NULL to just test for presence.
 */
bool segstore_get(const struct segstore *st, uint32_t id, struct seg_info *out);

/** Set or clear the pinned flag. Returns false when the id is unknown. */
bool segstore_pin(struct segstore *st, uint32_t id, bool pinned);

/** Number of records. */
size_t segstore_count(const struct segstore *st);

/** Sum of the `bytes` fields of all records. */
uint64_t segstore_bytes(const struct segstore *st);

/**
 * Copy up to @p max records, oldest first, into @p out.
 * @return the number of records copied.
 */
size_t segstore_list(const struct segstore *st, struct seg_info *out, size_t max);

/**
 * Retention by age: remove every unpinned segment whose newest sample is older than
 * @p cutoff_ts (that is, `last_ts < cutoff_ts`).
 * @return the number of segments removed.
 */
size_t segstore_purge_before(struct segstore *st, uint32_t cutoff_ts);

/**
 * Retention by size: remove unpinned segments, oldest first, until the total is at most
 * @p max_bytes or nothing removable is left.
 * @return the number of segments removed.
 */
size_t segstore_enforce_quota(struct segstore *st, uint64_t max_bytes);

#endif /* SEGSTORE_H */
