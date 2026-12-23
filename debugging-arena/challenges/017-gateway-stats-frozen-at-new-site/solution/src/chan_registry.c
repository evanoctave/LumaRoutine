#include "chan_registry.h"

#include <stdlib.h>
#include <string.h>

#define REG_INITIAL_CAPACITY 8u

void reg_init(chan_registry_t *reg)
{
    reg->items = NULL;
    reg->count = 0;
    reg->capacity = 0;
}

void reg_free(chan_registry_t *reg)
{
    free(reg->items);
    reg_init(reg);
}

static int reg_reserve(chan_registry_t *reg, size_t wanted)
{
    if (wanted <= reg->capacity) {
        return 0;
    }
    size_t cap = (reg->capacity == 0) ? REG_INITIAL_CAPACITY : reg->capacity;
    while (cap < wanted) {
        cap *= 2;                         /* amortised O(1) append */
    }
    channel_t *items = realloc(reg->items, cap * sizeof *items);
    if (items == NULL) {
        return -1;                        /* the old block is still valid and still owned */
    }
    reg->items = items;
    reg->capacity = cap;
    return 0;
}

static int name_fits(const char *text, size_t max)
{
    size_t len = (text != NULL) ? strlen(text) : 0;
    return len > 0 && len < max;
}

channel_t *reg_add(chan_registry_t *reg, const char *name, const char *unit)
{
    if (!name_fits(name, CHAN_NAME_MAX) || unit == NULL || strlen(unit) >= CHAN_UNIT_MAX) {
        return NULL;
    }
    if (reg_find(reg, name) != NULL) {
        return NULL;
    }
    if (reg_reserve(reg, reg->count + 1) != 0) {
        return NULL;
    }
    channel_t *ch = &reg->items[reg->count++];
    memset(ch, 0, sizeof *ch);
    strcpy(ch->name, name);               /* lengths checked above */
    strcpy(ch->unit, unit);
    return ch;
}

channel_t *reg_find(chan_registry_t *reg, const char *name)
{
    if (name == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < reg->count; i++) {
        if (strcmp(reg->items[i].name, name) == 0) {
            return &reg->items[i];
        }
    }
    return NULL;
}

size_t reg_index_of(const chan_registry_t *reg, const char *name)
{
    if (name == NULL) {
        return REG_NO_INDEX;
    }
    for (size_t i = 0; i < reg->count; i++) {
        if (strcmp(reg->items[i].name, name) == 0) {
            return i;
        }
    }
    return REG_NO_INDEX;
}

channel_t *reg_get(chan_registry_t *reg, size_t index)
{
    return (index < reg->count) ? &reg->items[index] : NULL;
}

size_t reg_count(const chan_registry_t *reg)
{
    return reg->count;
}

const channel_t *reg_at(const chan_registry_t *reg, size_t index)
{
    return (index < reg->count) ? &reg->items[index] : NULL;
}

void chan_record(channel_t *ch, int32_t value_milli)
{
    if (ch->samples == 0 || value_milli < ch->min) {
        ch->min = value_milli;
    }
    if (ch->samples == 0 || value_milli > ch->max) {
        ch->max = value_milli;
    }
    ch->last = value_milli;
    ch->sum += value_milli;
    ch->samples++;
}
