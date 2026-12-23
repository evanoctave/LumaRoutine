/**
 * @file uplink.h
 * @brief Outbound frame queue from the gateway to the cloud.
 *
 * Device handlers enqueue frames; one transmit thread calls uplink_pump() in a loop. The
 * pump hands the oldest frame to the transport (cellular modem, TLS socket, ...). A frame
 * the transport could not send stays at the head of the queue and is tried again by the
 * next pump. After a successful send the owning session is told (session_note_delivered).
 *
 * Thread safety: every function may be called from any thread. The transport is never
 * entered by two threads at the same time.
 */
#ifndef UPLINK_H
#define UPLINK_H

#include <stddef.h>
#include <stdint.h>

#define UPLINK_QUEUE_LEN   64u
#define UPLINK_MAX_PAYLOAD 48u

enum {
    UPLINK_OK      =  0,
    UPLINK_E_ARG   = -1,
    UPLINK_E_FULL  = -2,   /**< queue full, frame not taken        */
    UPLINK_E_SEND  = -3    /**< transport failed, frame kept       */
};

typedef struct {
    int      sid;                        /**< owning session                 */
    uint32_t seq;                        /**< sequence number in the session */
    uint8_t  len;
    uint8_t  data[UPLINK_MAX_PAYLOAD];
} uplink_frame_t;

/** Transport: send one frame. @return 0 on success, non-zero if it could not be sent. */
typedef int (*uplink_send_fn)(void *ctx, const uplink_frame_t *frame);

typedef struct {
    uint32_t enqueued;
    uint32_t sent;
    uint32_t send_errors;
    uint32_t dropped;      /**< removed by uplink_drop_session() */
    uint32_t pending;      /**< frames in the queue right now    */
} uplink_stats_t;

/** Empty the queue, zero the counters and install the transport. */
void uplink_init(uplink_send_fn send, void *ctx);

/** Queue a frame. @return UPLINK_OK, UPLINK_E_ARG or UPLINK_E_FULL. */
int uplink_enqueue(int sid, uint32_t seq, const void *data, size_t len);

/**
 * Try to send the oldest frame.
 * @return 1 if a frame was sent, 0 if the queue was empty, UPLINK_E_SEND if the transport
 *         failed (the frame stays queued).
 */
int uplink_pump(void);

/** Remove every queued frame of session @p sid. @return how many were removed. */
unsigned uplink_drop_session(int sid);

/** Copy the counters into @p out. */
void uplink_get_stats(uplink_stats_t *out);

#endif /* UPLINK_H */
