/* RAM index of log segments, see segstore.h. */
#include "segstore.h"

#include "mem.h"

struct seg {
    uint32_t    id;
    uint32_t    first_ts;
    uint32_t    last_ts;
    uint32_t    bytes;
    char       *label;      /* owned copy, NULL when the segment has no label */
    bool        pinned;
    struct seg *prev;
    struct seg *next;
};

struct segstore {
    struct seg *head;        /* oldest */
    struct seg *tail;        /* newest */
    size_t      count;
    uint64_t    bytes;
};

static void fill_info(const struct seg *s, struct seg_info *out)
{
    out->id = s->id;
    out->first_ts = s->first_ts;
    out->last_ts = s->last_ts;
    out->bytes = s->bytes;
    out->pinned = s->pinned;
    out->label = s->label;
}

static struct seg *find(const struct segstore *st, uint32_t id)
{
    /* Lookups are almost always for recent segments, so search from the newest end. */
    for (struct seg *s = st->tail; s != NULL; s = s->prev) {
        if (s->id == id) {
            return s;
        }
        if (s->id < id) {
            break;              /* ids increase towards the tail: it cannot be further down */
        }
    }
    return NULL;
}

/* Take a record out of the list and fix the totals. The record itself is left intact. */
static void unlink_seg(struct segstore *st, struct seg *s)
{
    if (s->prev != NULL) {
        s->prev->next = s->next;
    } else {
        st->head = s->next;
    }
    if (s->next != NULL) {
        s->next->prev = s->prev;
    } else {
        st->tail = s->prev;
    }
    st->count--;
    st->bytes -= s->bytes;
}

static void release_seg(struct seg *s)
{
    mem_free(s->label);
    mem_free(s);
}

struct segstore *segstore_create(void)
{
    return mem_calloc(1, sizeof(struct segstore));
}

void segstore_destroy(struct segstore *st)
{
    if (st == NULL) {
        return;
    }
    struct seg *s = st->head;
    while (s != NULL) {
        struct seg *next = s->next;
        release_seg(s);
        s = next;
    }
    mem_free(st);
}

int segstore_add(struct segstore *st, const struct seg_info *info)
{
    if (info->last_ts < info->first_ts) {
        return -1;
    }
    if (st->tail != NULL && info->id <= st->tail->id) {
        return -1;
    }

    struct seg *s = mem_calloc(1, sizeof *s);
    if (s == NULL) {
        return -1;
    }
    if (info->label != NULL) {
        s->label = mem_strdup(info->label);
        if (s->label == NULL) {
            mem_free(s);
            return -1;
        }
    }
    s->id = info->id;
    s->first_ts = info->first_ts;
    s->last_ts = info->last_ts;
    s->bytes = info->bytes;
    s->pinned = info->pinned;

    s->prev = st->tail;
    if (st->tail != NULL) {
        st->tail->next = s;
    } else {
        st->head = s;
    }
    st->tail = s;
    st->count++;
    st->bytes += s->bytes;
    return 0;
}

bool segstore_get(const struct segstore *st, uint32_t id, struct seg_info *out)
{
    const struct seg *s = find(st, id);
    if (s == NULL) {
        return false;
    }
    if (out != NULL) {
        fill_info(s, out);
    }
    return true;
}

bool segstore_pin(struct segstore *st, uint32_t id, bool pinned)
{
    struct seg *s = find(st, id);
    if (s == NULL) {
        return false;
    }
    s->pinned = pinned;
    return true;
}

size_t segstore_count(const struct segstore *st)
{
    return st->count;
}

uint64_t segstore_bytes(const struct segstore *st)
{
    return st->bytes;
}

size_t segstore_list(const struct segstore *st, struct seg_info *out, size_t max)
{
    size_t n = 0;
    for (const struct seg *s = st->head; s != NULL && n < max; s = s->next) {
        fill_info(s, &out[n++]);
    }
    return n;
}

size_t segstore_purge_before(struct segstore *st, uint32_t cutoff_ts)
{
    size_t removed = 0;

    struct seg *s = st->head;
    while (s != NULL) {
        /* Read the link before the record can be released: after release_seg() the record
         * no longer exists and nothing in it may be looked at. */
        struct seg *next = s->next;
        if (!s->pinned && s->last_ts < cutoff_ts) {
            unlink_seg(st, s);
            release_seg(s);
            removed++;
        }
        s = next;
    }
    return removed;
}

size_t segstore_enforce_quota(struct segstore *st, uint64_t max_bytes)
{
    size_t removed = 0;
    struct seg *s = st->head;

    while (s != NULL && st->bytes > max_bytes) {
        struct seg *next = s->next;
        if (!s->pinned) {
            unlink_seg(st, s);
            release_seg(s);
            removed++;
        }
        s = next;
    }
    return removed;
}
