/**
 * @file gw_ingest.h
 * @brief Entry point of the receive path: one datagram in, one decoded frame out.
 */
#ifndef GW_INGEST_H
#define GW_INGEST_H

#include <stddef.h>
#include <stdint.h>

#include "gw_frame.h"

/**
 * Decode one received datagram, update the traffic counters and hand the frame to the caller.
 * Called concurrently by every receive worker.
 *
 * @param buf,n  the datagram
 * @param out    receives the frame when the result is GW_OK (may be NULL)
 * @return GW_OK, GW_ERR_CRC or GW_ERR_FORMAT
 */
gw_status_t gw_ingest(const uint8_t *buf, size_t n, gw_frame_t *out);

#endif /* GW_INGEST_H */
