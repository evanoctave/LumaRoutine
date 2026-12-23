#include "devchan.h" /* first, so the header must compile on its own */

#include <stddef.h>

struct devchan {
    const devchan_config_t *cfg; /* NULL marks a free slot */
    uint32_t samples;
};

/* Internal linkage: none of these names leaves this translation unit. */
static devchan_t pool[DEVCHAN_MAX_CHANNELS];

static const char *const status_text[] = {
#define DEVCHAN_AS_TEXT(id, text) [id] = text,
    DEVCHAN_STATUS_LIST(DEVCHAN_AS_TEXT)
#undef DEVCHAN_AS_TEXT
};

_Static_assert(sizeof status_text / sizeof status_text[0] == DEVCHAN_STATUS_COUNT,
               "status_text must cover every status code");

static int wait_ready(const devchan_config_t *cfg)
{
    for (uint32_t i = 0; i < cfg->spin_limit; i++) {
        if ((*cfg->status & DEVCHAN_READY) != 0u) { /* a real load each pass */
            return 1;
        }
    }
    return 0;
}

devchan_status_t devchan_open(devchan_t **out, const devchan_config_t *cfg)
{
    if (out == NULL || cfg == NULL || cfg->status == NULL || cfg->data == NULL) {
        return DEVCHAN_ERR_ARG;
    }
    for (size_t i = 0; i < DEVCHAN_MAX_CHANNELS; i++) {
        if (pool[i].cfg == NULL) {
            pool[i].cfg = cfg;
            pool[i].samples = 0u;
            *out = &pool[i];
            return DEVCHAN_OK;
        }
    }
    return DEVCHAN_ERR_FULL;
}

devchan_status_t devchan_read(devchan_t *ch, uint16_t *sample)
{
    if (ch == NULL || sample == NULL) {
        return DEVCHAN_ERR_ARG;
    }
    if (!wait_ready(ch->cfg)) {
        return DEVCHAN_ERR_TIMEOUT;
    }
    /* Read the data register once; every further use is of the copy. */
    const uint16_t value = (uint16_t)(*ch->cfg->data & 0xFFFFu);
    *sample = value;
    ch->samples++;
    return value > ch->cfg->limit ? DEVCHAN_ERR_RANGE : DEVCHAN_OK;
}

uint32_t devchan_samples(const devchan_t *ch)
{
    return ch == NULL ? 0u : ch->samples;
}

const char *devchan_status_str(devchan_status_t status)
{
    /* The cast makes negative values large, so one comparison covers both ends. */
    if ((unsigned)status >= (unsigned)DEVCHAN_STATUS_COUNT) {
        return "unknown status";
    }
    return status_text[status];
}
