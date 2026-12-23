/** @file devchan.h
 *  @brief Threshold-checked input channels read from a data/status register pair.
 *
 *  Self-contained, usable from C11 and C++, and independent of where the
 *  registers live: the caller passes their addresses. No dynamic allocation.
 */
#ifndef DEVCHAN_H
#define DEVCHAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Single source of truth for the status codes: X(identifier, description). */
#define DEVCHAN_STATUS_LIST(X)                  \
    X(DEVCHAN_OK,          "ok")                \
    X(DEVCHAN_ERR_ARG,     "invalid argument")  \
    X(DEVCHAN_ERR_FULL,    "no free channel")   \
    X(DEVCHAN_ERR_TIMEOUT, "device not ready")  \
    X(DEVCHAN_ERR_RANGE,   "sample above limit")

typedef enum {
#define DEVCHAN_AS_ENUM(id, text) id,
    DEVCHAN_STATUS_LIST(DEVCHAN_AS_ENUM)
#undef DEVCHAN_AS_ENUM
    DEVCHAN_STATUS_COUNT
} devchan_status_t;

enum { DEVCHAN_READY = 1u << 0, DEVCHAN_MAX_CHANNELS = 2 };

/** Opaque: the layout is private to devchan.c. */
typedef struct devchan devchan_t;

/** Configuration. devchan copies nothing: the object must outlive the channel. */
typedef struct {
    const volatile uint32_t *status; /**< read-only for us, changed by hardware */
    const volatile uint32_t *data;   /**< read-only for us, changed by hardware */
    uint16_t limit;                  /**< largest acceptable sample             */
    uint32_t spin_limit;             /**< polls before giving up                */
} devchan_config_t;

/** Claim a channel from the static pool. */
devchan_status_t devchan_open(devchan_t **out, const devchan_config_t *cfg);

/** Wait for READY, read one sample, check it against the limit.
 *  @p sample is written for DEVCHAN_OK and DEVCHAN_ERR_RANGE. */
devchan_status_t devchan_read(devchan_t *ch, uint16_t *sample);

/** Number of successful or out-of-range samples read so far. */
uint32_t devchan_samples(const devchan_t *ch);

/** Static description; never NULL, never to be freed or modified. */
const char *devchan_status_str(devchan_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* DEVCHAN_H */
