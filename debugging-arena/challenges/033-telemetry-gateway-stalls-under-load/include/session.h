/**
 * @file session.h
 * @brief Table of the field devices currently connected to the telemetry gateway.
 *
 * A device connects (session_open), sends measurement frames that the gateway queues for
 * the cloud (see uplink.h), and eventually disconnects or times out (session_close).
 * Closing a session discards the frames of that session which are still waiting in the
 * uplink queue: the cloud rejects data that arrives after the "device offline" notice.
 *
 * Thread safety: every function may be called from any thread.
 */
#ifndef SESSION_H
#define SESSION_H

#include <stdbool.h>
#include <stdint.h>

#define SESSION_MAX 16

enum {
    SESSION_OK       =  0,
    SESSION_E_ARG    = -1,   /**< sid out of range, slot never used, or NULL pointer */
    SESSION_E_FULL   = -2,   /**< SESSION_MAX sessions are open                      */
    SESSION_E_CLOSED = -3    /**< session is already closed                          */
};

/** Millisecond clock supplied by the application (monotonic). */
typedef uint32_t (*session_clock_fn)(void);

typedef struct {
    bool     open;
    uint16_t device_id;
    uint32_t opened_at_ms;
    uint32_t closed_at_ms;        /**< valid when !open                               */
    uint32_t delivered;           /**< frames of this session acknowledged by the cloud */
    uint32_t last_delivered_seq;
    uint32_t last_delivery_ms;
    uint32_t dropped_on_close;    /**< queued frames discarded by session_close()      */
} session_info_t;

/** Forget all sessions and install the clock. */
void session_init(session_clock_fn clock);

/** Register a device. @return session id (0..SESSION_MAX-1) or SESSION_E_FULL. */
int session_open(uint16_t device_id);

/**
 * Close a session and discard its frames that are still queued for the uplink.
 * @return SESSION_OK, SESSION_E_ARG or SESSION_E_CLOSED.
 */
int session_close(int sid);

/**
 * Record that the cloud has taken frame @p seq of session @p sid. Called by the uplink
 * after a successful transmission. A frame that was already on the wire when its session
 * closed is still counted.
 */
int session_note_delivered(int sid, uint32_t seq);

/** Copy the state of a session slot into @p out. */
int session_get_info(int sid, session_info_t *out);

/** Number of sessions that are open right now. */
unsigned session_open_count(void);

#endif /* SESSION_H */
