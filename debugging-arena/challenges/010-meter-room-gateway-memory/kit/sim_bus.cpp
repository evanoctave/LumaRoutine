/**
 * @file sim_bus.cpp
 * @brief See sim_bus.hpp. Register r of device a reads as a * 1000 + r. READ-ONLY.
 */
#include "sim_bus.hpp"

#include "frame.hpp"

void SimBus::set_device(std::uint8_t address, Line line, std::uint32_t latency_ms)
{
    devices_[address] = Device{line, latency_ms};
}

Bus::TransactionId SimBus::send(const Bytes &request, ReplyHandler handler)
{
    const TransactionId id = next_id_++;
    waiting_.emplace(id, std::move(handler));

    const auto found = devices_.find(request.at(0));
    if (found == devices_.end() || found->second.line == Line::silent) {
        return id;
    }
    Device &device = found->second;

    const std::uint8_t address = request[0];
    const unsigned reg = static_cast<unsigned>(request.at(2)) << 8 | request.at(3);
    const unsigned value = address * 1000u + reg;
    Bytes reply{address, 0x03, 0x02, static_cast<std::uint8_t>(value >> 8),
                static_cast<std::uint8_t>(value & 0xFF)};
    append_crc(reply);
    if (device.line != Line::good) {
        reply.back() ^= 0x5A;
        if (device.line == Line::noisy_once) {
            device.line = Line::good;
        }
    }

    loop_.call_after(device.latency_ms, [this, id, reply = std::move(reply)] {
        auto node = waiting_.extract(id);
        if (!node.empty()) {
            node.mapped()(reply);
        }
    });
    return id;
}

void SimBus::abandon(TransactionId id)
{
    const auto node = waiting_.extract(id);
}
