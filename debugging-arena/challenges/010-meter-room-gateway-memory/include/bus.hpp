/**
 * @file bus.hpp
 * @brief The RS-485 master as the poller sees it: send a frame, maybe get a reply.
 */
#ifndef METER_BUS_HPP
#define METER_BUS_HPP

#include <cstdint>
#include <functional>
#include <vector>

using Bytes = std::vector<std::uint8_t>;

class Bus {
public:
    using TransactionId = std::uint64_t;
    using ReplyHandler = std::function<void(const Bytes &)>;

    virtual ~Bus() = default;

    /** Transmit @p request. @p handler runs at most once, later, if a reply arrives; the bus
     *  keeps it until then or until abandon(). */
    virtual TransactionId send(const Bytes &request, ReplyHandler handler) = 0;

    /** Stop waiting: the handler is destroyed without running. Unknown ids are ignored. */
    virtual void abandon(TransactionId id) = 0;
};

#endif
