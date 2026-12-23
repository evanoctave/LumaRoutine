/**
 * @file gateway.h
 * @brief Telemetry gateway core: channels, routes from field sources to channels, statistics.
 *
 * A *source* is one sensor on one field node, identified by a 16-bit id
 * (high byte = node address, low byte = sensor number). A *route* says which channel the
 * samples of a source are accounted on. Several sources may feed the same channel.
 *
 * Site configuration grammar (one statement per line, `#` starts a comment):
 *
 *     channel <name> <unit>
 *     route   <source-id> <channel-name>        source id in C notation (0x0102 or 258)
 *
 * A route may only name a channel that has already been defined. Statements may otherwise
 * appear in any order.
 */
#ifndef GW_GATEWAY_H
#define GW_GATEWAY_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define GW_OK        0
#define GW_EINVAL  (-1)   /**< bad argument, bad name, duplicate */
#define GW_ENOCHAN (-2)   /**< no such channel */
#define GW_ENOROUTE (-3)  /**< no route for this source */
#define GW_ENOMEM  (-4)

typedef struct gateway gateway_t;

/** Statistics of one channel, copied out of the gateway. Values in 1/1000 of the unit. */
typedef struct {
    uint32_t samples;
    int32_t  last;
    int32_t  min;
    int32_t  max;
    int64_t  sum;
} gw_stats_t;

/** @return a new, empty gateway, or NULL if memory is exhausted */
gateway_t *gw_create(void);

/** Release a gateway and everything it owns. NULL is allowed. */
void gw_destroy(gateway_t *gw);

/** Define a channel. @return GW_OK, GW_EINVAL (bad or duplicate name) or GW_ENOMEM */
int gw_add_channel(gateway_t *gw, const char *name, const char *unit);

/**
 * @brief Route a source to an existing channel.
 * @return GW_OK, GW_ENOCHAN, GW_EINVAL (source already routed) or GW_ENOMEM
 */
int gw_add_route(gateway_t *gw, uint16_t source_id, const char *channel_name);

/**
 * @brief Account one sample.
 * @return GW_OK, or GW_ENOROUTE if the source is unknown (counted, see gw_unrouted())
 */
int gw_ingest(gateway_t *gw, uint16_t source_id, int32_t value_milli);

/**
 * @brief Read a site configuration.
 * @param bad_line receives the 1-based number of the first rejected line (0 if none); may be NULL
 * @return GW_OK if every statement was accepted, otherwise the error of the first rejected line.
 *         Reading continues after an error, so the remaining valid statements still apply.
 */
int gw_load_config(gateway_t *gw, FILE *fp, unsigned *bad_line);

/** @return number of channels */
size_t gw_channel_count(const gateway_t *gw);

/** @return number of routes */
size_t gw_route_count(const gateway_t *gw);

/** @return how many samples were dropped because their source had no route */
unsigned long gw_unrouted(const gateway_t *gw);

/** Copy the statistics of a channel. @return GW_OK or GW_ENOCHAN */
int gw_channel_stats(const gateway_t *gw, const char *channel_name, gw_stats_t *out);

/** Print one line per channel in order of definition. */
void gw_print_stats(const gateway_t *gw, FILE *fp);

#endif /* GW_GATEWAY_H */
