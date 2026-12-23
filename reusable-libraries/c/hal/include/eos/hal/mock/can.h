/**
 * @file mock/can.h
 * @brief Virtual CAN bus joining several nodes, with identifier arbitration and filters.
 *
 * Host-side test double. Fixed-size storage inside the struct, no allocation, not thread safe.
 * The struct members are public so tests can inspect them; change them only through the calls.
 */
#ifndef EOS_HAL_MOCK_CAN_H
#define EOS_HAL_MOCK_CAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/hal/can.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EOS_HAL_MOCK_CAN_NODES     8u  /**< nodes per bus */
#define EOS_HAL_MOCK_CAN_MAILBOXES 3u  /**< transmit mailboxes per node */
#define EOS_HAL_MOCK_CAN_RX        16u /**< receive queue depth per node */
#define EOS_HAL_MOCK_CAN_FILTERS   8u  /**< filter slots per node */

/** A transmit mailbox. */
typedef struct {
    bool used;                 /**< holds a frame */
    uint32_t seq;              /**< queueing order, to break ties */
    eos_hal_can_frame_t frame; /**< pending frame */
} eos_hal_mock_can_mailbox_t;

/** One controller on the virtual bus. */
typedef struct {
    bool attached;                                                 /**< wired to a bus */
    bool configured;                                               /**< configure succeeded */
    bool bus_off;                                                  /**< disconnected by errors */
    uint32_t bitrate;                                              /**< configured rate */
    uint32_t next_seq;                                             /**< mailbox order counter */
    eos_hal_mock_can_mailbox_t mailbox[EOS_HAL_MOCK_CAN_MAILBOXES]; /**< pending TX */
    eos_hal_can_filter_t filters[EOS_HAL_MOCK_CAN_FILTERS];        /**< filter slots */
    bool filter_used[EOS_HAL_MOCK_CAN_FILTERS];                    /**< slot active */
    eos_hal_can_frame_t rx[EOS_HAL_MOCK_CAN_RX];                   /**< receive ring */
    size_t rx_head;                                                /**< oldest frame */
    size_t rx_count;                                               /**< frames waiting */
    size_t rx_overruns;                                            /**< frames lost, queue full */
} eos_hal_mock_can_node_t;

/** The wire. Frames move only when a test calls step or run. */
typedef struct {
    eos_hal_mock_can_node_t *nodes[EOS_HAL_MOCK_CAN_NODES]; /**< attached nodes */
    size_t node_count;                                      /**< how many */
    size_t frames_sent;                                     /**< frames that crossed the wire */
} eos_hal_mock_can_bus_t;

/** Reset a bus with no nodes. */
eos_status_t eos_hal_mock_can_bus_init(eos_hal_mock_can_bus_t *bus);
/** Reset a node (detached, unconfigured). Do this before attaching it. */
eos_status_t eos_hal_mock_can_node_init(eos_hal_mock_can_node_t *node);
/** Wire a caller-owned node to the bus. EOS_ERR_EXISTS if attached already, EOS_ERR_FULL. */
eos_status_t eos_hal_mock_can_attach(eos_hal_mock_can_bus_t *bus, eos_hal_mock_can_node_t *node);
/** Handle to give to the code under test. */
eos_hal_can_t eos_hal_mock_can_iface(eos_hal_mock_can_node_t *node);
/** Enter or leave bus-off; entering discards pending transmissions. */
eos_status_t eos_hal_mock_can_set_bus_off(eos_hal_mock_can_node_t *node, bool off);
/**
 * Transmit the pending frame that wins arbitration and deliver it to every other node with the
 * same bit rate. A frame needs such a node to acknowledge it, otherwise it stays pending.
 * @return EOS_OK if a frame was sent, EOS_ERR_EMPTY if none could be, EOS_ERR_ARG.
 */
eos_status_t eos_hal_mock_can_step(eos_hal_mock_can_bus_t *bus);
/** Step until nothing more can be sent. @return frames transmitted (0 if bus is NULL). */
size_t eos_hal_mock_can_run(eos_hal_mock_can_bus_t *bus);

#ifdef __cplusplus
}
#endif
#endif /* EOS_HAL_MOCK_CAN_H */
