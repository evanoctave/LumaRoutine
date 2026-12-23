/* Model-answer interface for the fictional XV-4. Declarations only, on purpose. */
#ifndef XV4_H
#define XV4_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define XV4_RING_LEN 256u /* power of two; 64 ms at 4000 samples/s */

typedef enum {
    XV4_OK = 0,
    XV4_ERR_ARG,     /* NULL pointer or bad configuration value */
    XV4_ERR_STATE,   /* call not allowed in the current state */
    XV4_ERR_BUSY     /* bus owned by someone else; try again */
} xv4_err_t;

typedef enum {
    XV4_ST_STOPPED, XV4_ST_RESET_WAIT, XV4_ST_PROBE, XV4_ST_CONFIGURE,
    XV4_ST_RUN_IDLE, XV4_ST_READ_STATUS, XV4_ST_READ_FIFO, XV4_ST_RECOVER,
    XV4_ST_FAILED
} xv4_state_t;

/* Platform operations. xfer_start must not block; completion is reported through
 * xv4_isr_xfer_done(). tx and rx stay valid until then. */
typedef struct {
    xv4_err_t (*xfer_start)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len);
    void (*xfer_abort)(void *ctx);
    bool (*drdy_is_low)(void *ctx);
    uint32_t (*now_us)(void *ctx);
} xv4_ops_t;

typedef struct {
    uint8_t rate_code;     /* 1..3 */
    uint8_t channel_mask;  /* 1..15 */
    uint8_t watermark;     /* 1..32 */
} xv4_config_t;

typedef struct {
    uint32_t t_us;        /* estimated sampling time */
    uint16_t value;       /* 0..4095 */
    uint8_t channel;      /* 0..3 */
    uint8_t gap_before;   /* non-zero: samples were lost before this one */
} xv4_sample_t;

typedef struct {
    uint32_t delivered, crc_errors, seq_gaps, device_overruns, ring_overflows;
    uint32_t xfer_errors, timeouts, recoveries;
} xv4_stats_t;

/* Public only so the caller can allocate it; fields are private to the driver. */
typedef struct {
    const xv4_ops_t *ops;
    void *ctx;
    xv4_config_t cfg;
    xv4_state_t state;
    xv4_stats_t stats;
    volatile bool drdy_event, xfer_event, xfer_failed;
    uint32_t deadline_us, last_progress_us;
    uint8_t retries, next_seq[4];
    uint16_t head, tail;
    xv4_sample_t ring[XV4_RING_LEN];
    uint8_t tx[1 + 32 * 3], rx[1 + 32 * 3];
} xv4_t;

/* Main context only, never blocking. */
xv4_err_t xv4_init(xv4_t *dev, const xv4_ops_t *ops, void *ctx, const xv4_config_t *cfg);
xv4_err_t xv4_start(xv4_t *dev);   /* begins reset and configuration */
xv4_err_t xv4_stop(xv4_t *dev);    /* aborts a transfer, returns to STOPPED */
void xv4_process(xv4_t *dev);      /* call at least every 1 ms */
size_t xv4_read(xv4_t *dev, xv4_sample_t *out, size_t max);
xv4_state_t xv4_state(const xv4_t *dev);
xv4_err_t xv4_get_stats(const xv4_t *dev, xv4_stats_t *out);

/* Interrupt context: set a flag and return. */
void xv4_isr_drdy(xv4_t *dev);
void xv4_isr_xfer_done(xv4_t *dev, bool ok);

#endif
