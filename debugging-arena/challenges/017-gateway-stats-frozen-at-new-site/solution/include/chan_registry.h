/**
 * @file chan_registry.h
 * @brief The set of measurement channels a gateway knows, with running statistics.
 *
 * A channel is a named quantity ("drum_level", "bar") that one or more field sensors report.
 * The registry owns the channel records; it grows on demand, because the number of channels
 * is only known after the site configuration has been read.
 *
 * LIFETIME RULE: the records live in one contiguous block that is reallocated when it grows.
 * A `channel_t *` obtained from this API is therefore valid only until the next reg_add()
 * (or reg_free()). Never store one. The stable handle of a channel is its *index*: indices
 * are assigned in order of creation and never change.
 */
#ifndef GW_CHAN_REGISTRY_H
#define GW_CHAN_REGISTRY_H

#include <stddef.h>
#include <stdint.h>

#define CHAN_NAME_MAX 16   /**< including the terminator */
#define CHAN_UNIT_MAX 8    /**< including the terminator */

/** One channel. Values are fixed-point: 1/1000 of the unit. */
typedef struct {
    char     name[CHAN_NAME_MAX];
    char     unit[CHAN_UNIT_MAX];
    uint32_t samples;
    int32_t  last;
    int32_t  min;
    int32_t  max;
    int64_t  sum;
} channel_t;

typedef struct {
    channel_t *items;
    size_t     count;
    size_t     capacity;
} chan_registry_t;

/** Make an empty registry. Allocates nothing. */
void reg_init(chan_registry_t *reg);

/** Release all memory of the registry and make it empty again. */
void reg_free(chan_registry_t *reg);

/**
 * @brief Add a channel. May move every existing record (see the lifetime rule above).
 * @return the new channel, or NULL if the name is empty, too long, already present,
 *         or memory is exhausted
 */
channel_t *reg_add(chan_registry_t *reg, const char *name, const char *unit);

/** @return the channel called `name`, or NULL. See the lifetime rule above. */
channel_t *reg_find(chan_registry_t *reg, const char *name);

/** Value returned by reg_index_of() when there is no such channel. */
#define REG_NO_INDEX ((size_t)-1)

/** @return the stable index of the channel called `name`, or REG_NO_INDEX */
size_t reg_index_of(const chan_registry_t *reg, const char *name);

/** @return the channel with this index for immediate use, or NULL if out of range */
channel_t *reg_get(chan_registry_t *reg, size_t index);

/** @return number of channels */
size_t reg_count(const chan_registry_t *reg);

/** @return channel number `index` in order of creation, or NULL if out of range */
const channel_t *reg_at(const chan_registry_t *reg, size_t index);

/** Account one sample on a channel. */
void chan_record(channel_t *ch, int32_t value_milli);

#endif /* GW_CHAN_REGISTRY_H */
