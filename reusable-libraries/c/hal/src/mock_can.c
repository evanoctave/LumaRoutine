#include "eos/hal/mock/can.h"

#include <string.h>

/*
 * The arbitration field as the wire sees it, most significant bit first; 0 is dominant, so the
 * smallest key wins.
 *   standard: ID[10:0], RTR, IDE=0
 *   extended: ID[28:18], SRR=1, IDE=1, ID[17:0], RTR
 */
static uint32_t arbitration_key(const eos_hal_can_frame_t *f)
{
    uint32_t rtr = f->remote ? 1u : 0u;
    if (!f->extended) {
        return (f->id << 21) | (rtr << 20);
    }
    return ((f->id >> 18) << 21) | (1u << 20) | (1u << 19) | ((f->id & 0x3FFFFu) << 1) | rtr;
}

static bool accepts(const eos_hal_mock_can_node_t *n, const eos_hal_can_frame_t *f)
{
    bool any_filter = false;
    for (size_t i = 0u; i < EOS_HAL_MOCK_CAN_FILTERS; i++) {
        if (!n->filter_used[i]) {
            continue;
        }
        any_filter = true;
        const eos_hal_can_filter_t *flt = &n->filters[i];
        if (flt->extended == f->extended && ((flt->id ^ f->id) & flt->mask) == 0u) {
            return true;
        }
    }
    return !any_filter;
}

static void deliver(eos_hal_mock_can_node_t *n, const eos_hal_can_frame_t *f)
{
    if (!accepts(n, f)) {
        return;
    }
    if (n->rx_count == EOS_HAL_MOCK_CAN_RX) {
        n->rx_overruns++;
        return;
    }
    n->rx[(n->rx_head + n->rx_count) % EOS_HAL_MOCK_CAN_RX] = *f;
    n->rx_count++;
}

static eos_status_t op_configure(void *ctx, uint32_t bitrate)
{
    eos_hal_mock_can_node_t *n = ctx;
    n->bitrate = bitrate;
    n->configured = true;
    n->bus_off = false;
    n->rx_head = 0u;
    n->rx_count = 0u;
    n->rx_overruns = 0u;
    memset(n->mailbox, 0, sizeof n->mailbox);
    memset(n->filter_used, 0, sizeof n->filter_used);
    return EOS_OK;
}

static eos_status_t op_send(void *ctx, const eos_hal_can_frame_t *frame)
{
    eos_hal_mock_can_node_t *n = ctx;
    if (!n->configured) {
        return EOS_ERR_STATE;
    }
    if (n->bus_off) {
        return EOS_ERR_IO;
    }
    for (size_t i = 0u; i < EOS_HAL_MOCK_CAN_MAILBOXES; i++) {
        eos_hal_mock_can_mailbox_t *box = &n->mailbox[i];
        if (box->used) {
            continue;
        }
        box->used = true;
        box->seq = n->next_seq++;
        box->frame = *frame;
        /* Receivers must not see stale bytes beyond the payload. */
        size_t valid = frame->remote ? 0u : frame->dlc;
        memset(&box->frame.data[valid], 0, EOS_HAL_CAN_MAX_DLC - valid);
        return EOS_OK;
    }
    return EOS_ERR_BUSY;
}

static eos_status_t op_receive(void *ctx, eos_hal_can_frame_t *frame)
{
    eos_hal_mock_can_node_t *n = ctx;
    if (!n->configured) {
        return EOS_ERR_STATE;
    }
    if (n->rx_count == 0u) {
        return EOS_ERR_AGAIN;
    }
    *frame = n->rx[n->rx_head];
    n->rx_head = (n->rx_head + 1u) % EOS_HAL_MOCK_CAN_RX;
    n->rx_count--;
    return EOS_OK;
}

static eos_status_t op_set_filter(void *ctx, size_t index, const eos_hal_can_filter_t *filter)
{
    eos_hal_mock_can_node_t *n = ctx;
    if (!n->configured) {
        return EOS_ERR_STATE;
    }
    if (index >= EOS_HAL_MOCK_CAN_FILTERS) {
        return EOS_ERR_RANGE;
    }
    n->filter_used[index] = filter != NULL;
    if (filter != NULL) {
        n->filters[index] = *filter;
    }
    return EOS_OK;
}

static const eos_hal_can_ops_t mock_ops = { op_configure, op_send, op_receive, op_set_filter };

eos_status_t eos_hal_mock_can_bus_init(eos_hal_mock_can_bus_t *bus)
{
    if (bus == NULL) {
        return EOS_ERR_ARG;
    }
    memset(bus, 0, sizeof *bus);
    return EOS_OK;
}

eos_status_t eos_hal_mock_can_node_init(eos_hal_mock_can_node_t *node)
{
    if (node == NULL) {
        return EOS_ERR_ARG;
    }
    memset(node, 0, sizeof *node);
    return EOS_OK;
}

eos_status_t eos_hal_mock_can_attach(eos_hal_mock_can_bus_t *bus, eos_hal_mock_can_node_t *node)
{
    if (bus == NULL || node == NULL) {
        return EOS_ERR_ARG;
    }
    if (node->attached) {
        return EOS_ERR_EXISTS;
    }
    if (bus->node_count == EOS_HAL_MOCK_CAN_NODES) {
        return EOS_ERR_FULL;
    }
    bus->nodes[bus->node_count++] = node;
    node->attached = true;
    return EOS_OK;
}

eos_hal_can_t eos_hal_mock_can_iface(eos_hal_mock_can_node_t *node)
{
    eos_hal_can_t h = { node != NULL ? &mock_ops : NULL, node };
    return h;
}

eos_status_t eos_hal_mock_can_set_bus_off(eos_hal_mock_can_node_t *node, bool off)
{
    if (node == NULL) {
        return EOS_ERR_ARG;
    }
    node->bus_off = off;
    if (off) {
        memset(node->mailbox, 0, sizeof node->mailbox);
    }
    return EOS_OK;
}

static bool online(const eos_hal_mock_can_node_t *n)
{
    return n->configured && !n->bus_off;
}

static bool has_listener(const eos_hal_mock_can_bus_t *bus, const eos_hal_mock_can_node_t *tx)
{
    for (size_t i = 0u; i < bus->node_count; i++) {
        const eos_hal_mock_can_node_t *n = bus->nodes[i];
        if (n != tx && online(n) && n->bitrate == tx->bitrate) {
            return true;
        }
    }
    return false;
}

eos_status_t eos_hal_mock_can_step(eos_hal_mock_can_bus_t *bus)
{
    if (bus == NULL) {
        return EOS_ERR_ARG;
    }
    eos_hal_mock_can_node_t *winner = NULL;
    eos_hal_mock_can_mailbox_t *best = NULL;
    uint32_t best_key = 0u;
    for (size_t i = 0u; i < bus->node_count; i++) {
        eos_hal_mock_can_node_t *n = bus->nodes[i];
        if (!online(n) || !has_listener(bus, n)) {
            continue;
        }
        for (size_t j = 0u; j < EOS_HAL_MOCK_CAN_MAILBOXES; j++) {
            eos_hal_mock_can_mailbox_t *box = &n->mailbox[j];
            if (!box->used) {
                continue;
            }
            uint32_t key = arbitration_key(&box->frame);
            /* Equal keys: first queued within a node, first attached between nodes. */
            if (best == NULL || key < best_key ||
                (key == best_key && n == winner && box->seq < best->seq)) {
                winner = n;
                best = box;
                best_key = key;
            }
        }
    }
    if (best == NULL) {
        return EOS_ERR_EMPTY;
    }
    for (size_t i = 0u; i < bus->node_count; i++) {
        eos_hal_mock_can_node_t *n = bus->nodes[i];
        if (n != winner && online(n) && n->bitrate == winner->bitrate) {
            deliver(n, &best->frame);
        }
    }
    best->used = false;
    bus->frames_sent++;
    return EOS_OK;
}

size_t eos_hal_mock_can_run(eos_hal_mock_can_bus_t *bus)
{
    size_t sent = 0u;
    while (eos_hal_mock_can_step(bus) == EOS_OK) {
        sent++;
    }
    return sent;
}
