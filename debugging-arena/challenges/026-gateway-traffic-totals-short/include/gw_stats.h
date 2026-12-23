/**
 * @file gw_stats.h
 * @brief Per-link traffic counters of the telemetry gateway.
 *
 * Every receive worker reports each frame it has decoded with gw_stats_on_frame(). The
 * management interface reads the counters with gw_stats_snapshot() / gw_stats_totals() and
 * the billing export relies on them being exact: after N frames have been reported, the
 * counters say N.
 *
 * All functions may be called from any thread at any time.
 */
#ifndef GW_STATS_H
#define GW_STATS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GW_MAX_LINKS 8u

typedef struct {
    uint64_t frames;       /**< frames accepted (checksum good) */
    uint64_t bytes;        /**< payload bytes of the accepted frames */
    uint64_t crc_errors;   /**< frames rejected because of a bad checksum */
    uint32_t min_len;      /**< shortest accepted payload; 0 while frames == 0 */
    uint32_t max_len;      /**< longest accepted payload */
} gw_link_stats_t;

/** Reset every counter and prepare the module. Call once before the workers start. */
void gw_stats_init(void);

/**
 * Account for one decoded frame.
 * @param link    link id; values >= GW_MAX_LINKS are counted as format errors
 * @param len     payload length in bytes
 * @param crc_ok  false when the frame failed its checksum
 */
void gw_stats_on_frame(unsigned link, size_t len, bool crc_ok);

/** Account for input that could not be parsed as a frame at all. */
void gw_stats_on_format_error(void);

/** Copy the counters of one link. @return 0, or -1 when @p link is out of range. */
int gw_stats_snapshot(unsigned link, gw_link_stats_t *out);

/** Sum over all links (min_len / max_len are the extremes over all links). */
void gw_stats_totals(gw_link_stats_t *out);

/** Number of inputs reported with gw_stats_on_format_error() or with an invalid link id. */
uint64_t gw_stats_format_errors(void);

/** Zero all counters (management command "stats clear"). */
void gw_stats_reset(void);

/**
 * Render the table shown by the management command "stats show".
 * @return number of characters written (excluding the terminating NUL), like snprintf.
 */
int gw_stats_format(char *buf, size_t cap);

#endif /* GW_STATS_H */
