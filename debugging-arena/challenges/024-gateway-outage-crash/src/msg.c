#include "msg.h"

#include <string.h>

#include "mem.h"

msg_t *msg_new(uint32_t seq, uint32_t t_ms, uint16_t node, msg_kind_t kind,
               const void *payload, size_t len)
{
    if (len > MSG_MAX_PAYLOAD) {
        return NULL;
    }
    msg_t *m = mem_alloc(sizeof *m + len);
    if (m == NULL) {
        return NULL;
    }
    m->refs = 1;
    m->seq = seq;
    m->t_ms = t_ms;
    m->node = node;
    m->kind = (uint8_t)kind;
    m->len = (uint8_t)len;
    if (len != 0) {
        memcpy(m->payload, payload, len);
    }
    return m;
}

msg_t *msg_ref(msg_t *m)
{
    m->refs++;
    return m;
}

void msg_unref(msg_t *m)
{
    if (m != NULL && --m->refs == 0) {
        mem_free(m);
    }
}
