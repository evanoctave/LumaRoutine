/* registry.c - frame parsing and node bookkeeping. Contract: include/registry.h. */
#include "registry.h"

#include <string.h>

enum { FRAME_ANNOUNCE = 1, FRAME_LEAVE = 2 };
enum { TAG_NAME = 1, TAG_LOCATION = 2, TAG_VERSION = 3 };

typedef struct {
    const uint8_t *bytes;
    uint8_t        len;
} field_t;

typedef struct {
    field_t name;
    field_t location;
    field_t version;
} announce_t;

/* Walk the field list; every field must lie completely inside the frame. */
static int parse_fields(const uint8_t *p, size_t len, announce_t *out)
{
    static const uint8_t empty[1] = { 0 };
    const field_t        none = { empty, 0 };

    out->name = none;
    out->location = none;
    out->version = none;

    size_t at = 0;
    while (at < len) {
        if (len - at < 2u) {
            return -1;
        }
        uint8_t tag = p[at];
        field_t f = { p + at + 2u, p[at + 1u] };
        if (f.len > len - at - 2u) {
            return -1;
        }
        if (memchr(f.bytes, 0, f.len) != NULL) {
            return -1;
        }
        switch (tag) {
        case TAG_NAME:     out->name = f;     break;
        case TAG_LOCATION: out->location = f; break;
        case TAG_VERSION:  out->version = f;  break;
        default:           break;
        }
        at += 2u + f.len;
    }
    return 0;
}

static int index_of(const registry_t *r, uint16_t node_id)
{
    for (int i = 0; i < REG_MAX_NODES; i++) {
        if (r->node[i] != NULL && r->node[i]->node_id == node_id) {
            return i;
        }
    }
    return -1;
}

static int free_index(const registry_t *r)
{
    for (int i = 0; i < REG_MAX_NODES; i++) {
        if (r->node[i] == NULL) {
            return i;
        }
    }
    return -1;
}

static char *put_string(char *dst, field_t f)
{
    memcpy(dst, f.bytes, f.len);
    dst[f.len] = '\0';
    return dst + f.len + 1;
}

static reg_status_t announce(registry_t *r, uint16_t node_id, const announce_t *a)
{
    /* three lengths of up to 255 each: the sum needs more than 8 bits */
    size_t need = (size_t)a->name.len + a->location.len + a->version.len + 3u;
    if (need > REG_TEXT_MAX) {
        return REG_ERR_TOO_LONG;
    }

    int i = index_of(r, node_id);
    if (i < 0) {
        i = free_index(r);
        if (i < 0) {
            return REG_ERR_FULL;
        }
        r->node[i] = pool_alloc(&r->pool);
        if (r->node[i] == NULL) {
            return REG_ERR_FULL;
        }
    }

    node_record_t *n = r->node[i];
    n->node_id = node_id;
    char *at = put_string(n->text, a->name);
    n->location_at = (uint8_t)(at - n->text);
    at = put_string(at, a->location);
    n->version_at = (uint8_t)(at - n->text);
    put_string(at, a->version);
    return REG_OK;
}

static reg_status_t leave(registry_t *r, uint16_t node_id)
{
    int i = index_of(r, node_id);
    if (i < 0) {
        return REG_ERR_UNKNOWN;
    }
    pool_free(&r->pool, r->node[i]);
    r->node[i] = NULL;
    return REG_OK;
}

static reg_status_t dispatch(registry_t *r, const uint8_t *frame, size_t len)
{
    if (frame == NULL || len < 3u) {
        return REG_ERR_FRAME;
    }
    uint16_t node_id = (uint16_t)(frame[1] | (frame[2] << 8));
    if (node_id == 0u) {
        return REG_ERR_FRAME;
    }
    if (frame[0] == FRAME_LEAVE) {
        return (len == 3u) ? leave(r, node_id) : REG_ERR_FRAME;
    }
    if (frame[0] != FRAME_ANNOUNCE) {
        return REG_ERR_FRAME;
    }
    announce_t a;
    if (parse_fields(frame + 3, len - 3u, &a) != 0) {
        return REG_ERR_FRAME;
    }
    return announce(r, node_id, &a);
}

int registry_init(registry_t *r, void *storage, size_t storage_len)
{
    memset(r, 0, sizeof *r);
    if (storage_len < REG_STORAGE_BYTES) {
        return -1;
    }
    size_t blocks = pool_init(&r->pool, storage, REG_STORAGE_BYTES, sizeof(node_record_t));
    return (blocks == REG_MAX_NODES) ? 0 : -1;
}

reg_status_t registry_handle(registry_t *r, const uint8_t *frame, size_t len)
{
    reg_status_t s = dispatch(r, frame, len);
    if (s != REG_OK) {
        r->rejected++;
    }
    return s;
}

const node_record_t *registry_find(const registry_t *r, uint16_t node_id)
{
    int i = index_of(r, node_id);
    return (i < 0) ? NULL : r->node[i];
}

size_t registry_count(const registry_t *r)
{
    size_t n = 0;
    for (int i = 0; i < REG_MAX_NODES; i++) {
        n += (r->node[i] != NULL);
    }
    return n;
}

const char *reg_status_name(reg_status_t s)
{
    switch (s) {
    case REG_OK:           return "ok";
    case REG_ERR_FRAME:    return "bad frame";
    case REG_ERR_TOO_LONG: return "too long";
    case REG_ERR_FULL:     return "registry full";
    case REG_ERR_UNKNOWN:  return "unknown node";
    }
    return "?";
}
