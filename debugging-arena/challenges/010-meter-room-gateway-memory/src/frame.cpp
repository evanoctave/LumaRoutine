/**
 * @file frame.cpp
 * @brief See frame.hpp.
 */
#include "frame.hpp"

std::uint16_t crc16_modbus(const std::uint8_t *data, std::size_t len)
{
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            const bool lsb = (crc & 1u) != 0;
            crc >>= 1;
            if (lsb) {
                crc ^= 0xA001;
            }
        }
    }
    return crc;
}

void append_crc(Bytes &frame)
{
    const std::uint16_t crc = crc16_modbus(frame.data(), frame.size());
    frame.push_back(static_cast<std::uint8_t>(crc & 0xFF));
    frame.push_back(static_cast<std::uint8_t>(crc >> 8));
}

Bytes make_read_request(std::uint8_t address, std::uint16_t reg)
{
    Bytes frame{address, 0x03, static_cast<std::uint8_t>(reg >> 8),
                static_cast<std::uint8_t>(reg & 0xFF), 0x00, 0x01};
    append_crc(frame);
    return frame;
}

std::optional<std::uint16_t> parse_read_reply(const Bytes &reply, std::uint8_t address)
{
    if (reply.size() != 7 || reply[0] != address || reply[1] != 0x03 || reply[2] != 2) {
        return std::nullopt;
    }
    const std::uint16_t crc = crc16_modbus(reply.data(), 5);
    if (reply[5] != (crc & 0xFF) || reply[6] != (crc >> 8)) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(reply[3] << 8 | reply[4]);
}
