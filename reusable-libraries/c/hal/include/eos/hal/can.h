/**
 * @file can.h
 * @brief Classic CAN (up to 8 data bytes, not CAN FD) controller interface.
 *
 * send and receive never block and are O(1) in the controller; configure and set_filter are for
 * initialisation code. One context may send while another receives.
 *
 * Filtering: with no filter active every frame is received. With one or more active, a frame is
 * received if it matches any of them: same identifier type and (frame.id & mask) == (id & mask).
 */
#ifndef EOS_HAL_CAN_H
#define EOS_HAL_CAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_CAN_STD_ID_MAX 0x7FFu      /**< largest 11-bit identifier */
#define EOS_HAL_CAN_EXT_ID_MAX 0x1FFFFFFFu /**< largest 29-bit identifier */
#define EOS_HAL_CAN_MAX_DLC    8u          /**< largest data length */

/** One frame. */
typedef struct {
    uint32_t id;                       /**< identifier; lower values win arbitration */
    bool extended;                     /**< true for a 29-bit identifier */
    bool remote;                       /**< remote request frame: carries dlc but no data */
    uint8_t dlc;                       /**< data length, 0..8 */
    uint8_t data[EOS_HAL_CAN_MAX_DLC]; /**< payload; only the first dlc bytes are meaningful */
} eos_hal_can_frame_t;

/** One acceptance filter. */
typedef struct {
    uint32_t id;   /**< identifier to compare with */
    uint32_t mask; /**< 1 bits are compared, 0 bits are "don't care" */
    bool extended; /**< which identifier type this filter accepts */
} eos_hal_can_filter_t;

/** Operations an implementation provides. */
typedef struct {
    /** Set the bit rate, clear all filters and queues, and join the bus. */
    eos_status_t (*configure)(void *ctx, uint32_t bitrate);
    /**
     * Put a frame in a free transmit mailbox. EOS_OK means "queued", not "delivered".
     * EOS_ERR_BUSY if all mailboxes are full, EOS_ERR_IO if the controller is bus-off,
     * EOS_ERR_STATE before configure. ISR: yes.
     */
    eos_status_t (*send)(void *ctx, const eos_hal_can_frame_t *frame);
    /** Take the oldest received frame, or EOS_ERR_AGAIN. EOS_ERR_STATE before configure. */
    eos_status_t (*receive)(void *ctx, eos_hal_can_frame_t *frame);
    /** Activate filter slot @p index, or deactivate it with NULL. EOS_ERR_RANGE: no such slot. */
    eos_status_t (*set_filter)(void *ctx, size_t index, const eos_hal_can_filter_t *filter);
} eos_hal_can_ops_t;

/** A CAN controller. */
typedef struct {
    const eos_hal_can_ops_t *ops; /**< function table */
    void *ctx;                    /**< implementation state */
} eos_hal_can_t;

/** Configure the controller. EOS_ERR_ARG for NULL or bit rate 0. */
static inline eos_status_t eos_hal_can_configure(const eos_hal_can_t *can, uint32_t bitrate)
{
    if (can == NULL || can->ops == NULL || bitrate == 0u) {
        return EOS_ERR_ARG;
    }
    if (can->ops->configure == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return can->ops->configure(can->ctx, bitrate);
}

/** Queue a frame. EOS_ERR_ARG for NULL, dlc above 8 or an identifier too wide for its type. */
static inline eos_status_t eos_hal_can_send(const eos_hal_can_t *can,
                                            const eos_hal_can_frame_t *frame)
{
    if (can == NULL || can->ops == NULL || frame == NULL || frame->dlc > EOS_HAL_CAN_MAX_DLC ||
        frame->id > (frame->extended ? EOS_HAL_CAN_EXT_ID_MAX : EOS_HAL_CAN_STD_ID_MAX)) {
        return EOS_ERR_ARG;
    }
    if (can->ops->send == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return can->ops->send(can->ctx, frame);
}

/** Non-blocking receive; see ::eos_hal_can_ops_t::receive. */
static inline eos_status_t eos_hal_can_receive(const eos_hal_can_t *can,
                                               eos_hal_can_frame_t *frame)
{
    if (can == NULL || can->ops == NULL || frame == NULL) {
        return EOS_ERR_ARG;
    }
    if (can->ops->receive == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return can->ops->receive(can->ctx, frame);
}

/** Set or (NULL) clear a filter. EOS_ERR_ARG if id or mask is too wide for the type. */
static inline eos_status_t eos_hal_can_set_filter(const eos_hal_can_t *can, size_t index,
                                                  const eos_hal_can_filter_t *filter)
{
    if (can == NULL || can->ops == NULL) {
        return EOS_ERR_ARG;
    }
    if (filter != NULL) {
        uint32_t max = filter->extended ? EOS_HAL_CAN_EXT_ID_MAX : EOS_HAL_CAN_STD_ID_MAX;
        if (filter->id > max || filter->mask > max) {
            return EOS_ERR_ARG;
        }
    }
    if (can->ops->set_filter == NULL) {
        return EOS_ERR_UNSUPPORTED;
    }
    return can->ops->set_filter(can->ctx, index, filter);
}

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_CAN_H */
