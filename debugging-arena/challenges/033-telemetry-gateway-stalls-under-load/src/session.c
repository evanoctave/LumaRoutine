/* Device session table. API contract: include/session.h. */
#include "session.h"
#include "uplink.h"

#include <pthread.h>
#include <stddef.h>
#include <string.h>

typedef struct {
    bool           used;      /* slot has held a session since session_init() */
    session_info_t info;
} slot_t;

static pthread_mutex_t  s_lock = PTHREAD_MUTEX_INITIALIZER;
static slot_t           s_slot[SESSION_MAX];
static session_clock_fn s_clock;

static uint32_t now_ms(void)
{
    return (s_clock != NULL) ? s_clock() : 0u;
}

static slot_t *slot_for(int sid)
{
    if (sid < 0 || sid >= SESSION_MAX || !s_slot[sid].used) {
        return NULL;
    }
    return &s_slot[sid];
}

void session_init(session_clock_fn clock)
{
    pthread_mutex_lock(&s_lock);
    memset(s_slot, 0, sizeof s_slot);
    s_clock = clock;
    pthread_mutex_unlock(&s_lock);
}

int session_open(uint16_t device_id)
{
    int sid = SESSION_E_FULL;

    pthread_mutex_lock(&s_lock);
    for (int i = 0; i < SESSION_MAX; i++) {
        if (!s_slot[i].used || !s_slot[i].info.open) {
            memset(&s_slot[i], 0, sizeof s_slot[i]);
            s_slot[i].used = true;
            s_slot[i].info.open = true;
            s_slot[i].info.device_id = device_id;
            s_slot[i].info.opened_at_ms = now_ms();
            sid = i;
            break;
        }
    }
    pthread_mutex_unlock(&s_lock);
    return sid;
}

int session_close(int sid)
{
    int rc = SESSION_OK;

    pthread_mutex_lock(&s_lock);
    slot_t *slot = slot_for(sid);
    if (slot == NULL) {
        rc = SESSION_E_ARG;
    } else if (!slot->info.open) {
        rc = SESSION_E_CLOSED;
    } else {
        slot->info.open = false;
        slot->info.closed_at_ms = now_ms();
        /* Frames still queued for the cloud are worthless once the device is gone. */
        slot->info.dropped_on_close = uplink_drop_session(sid);
    }
    pthread_mutex_unlock(&s_lock);
    return rc;
}

int session_note_delivered(int sid, uint32_t seq)
{
    int rc = SESSION_OK;

    pthread_mutex_lock(&s_lock);
    slot_t *slot = slot_for(sid);
    if (slot == NULL) {
        rc = SESSION_E_ARG;
    } else {
        slot->info.delivered++;
        slot->info.last_delivered_seq = seq;
        slot->info.last_delivery_ms = now_ms();
    }
    pthread_mutex_unlock(&s_lock);
    return rc;
}

int session_get_info(int sid, session_info_t *out)
{
    int rc = SESSION_OK;

    if (out == NULL) {
        return SESSION_E_ARG;
    }
    pthread_mutex_lock(&s_lock);
    const slot_t *slot = slot_for(sid);
    if (slot == NULL) {
        rc = SESSION_E_ARG;
    } else {
        *out = slot->info;
    }
    pthread_mutex_unlock(&s_lock);
    return rc;
}

unsigned session_open_count(void)
{
    unsigned n = 0u;

    pthread_mutex_lock(&s_lock);
    for (int i = 0; i < SESSION_MAX; i++) {
        if (s_slot[i].used && s_slot[i].info.open) {
            n++;
        }
    }
    pthread_mutex_unlock(&s_lock);
    return n;
}
