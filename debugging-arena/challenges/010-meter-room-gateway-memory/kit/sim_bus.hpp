/**
 * @file sim_bus.hpp
 * @brief Simulated RS-485 segment with a few register devices. READ-ONLY part of the kit.
 */
#ifndef KIT_SIM_BUS_HPP
#define KIT_SIM_BUS_HPP

#include <map>

#include "bus.hpp"
#include "event_loop.hpp"

class SimBus : public Bus {
public:
    enum class Line {
        good,        ///< replies after the latency
        silent,      ///< never replies (unplugged, or the request is lost)
        noisy,       ///< replies with a damaged checksum
        noisy_once   ///< damages the next reply only, then good
    };

    explicit SimBus(EventLoop &loop) : loop_(loop) {}

    void set_device(std::uint8_t address, Line line, std::uint32_t latency_ms = 20);

    TransactionId send(const Bytes &request, ReplyHandler handler) override;
    void abandon(TransactionId id) override;

    /** Transactions still waiting for a reply. */
    std::size_t waiting() const { return waiting_.size(); }

private:
    struct Device {
        Line line = Line::good;
        std::uint32_t latency_ms = 20;
    };

    EventLoop &loop_;
    std::map<std::uint8_t, Device> devices_;
    std::map<TransactionId, ReplyHandler> waiting_;
    TransactionId next_id_ = 1;
};

#endif
