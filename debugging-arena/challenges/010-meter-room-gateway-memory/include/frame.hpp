/**
 * @file frame.hpp
 * @brief Modbus RTU framing for "read one holding register".
 */
#ifndef METER_FRAME_HPP
#define METER_FRAME_HPP

#include <cstddef>
#include <cstdint>
#include <optional>

#include "bus.hpp"

std::uint16_t crc16_modbus(const std::uint8_t *data, std::size_t len);

/** Append the CRC of @p frame to it, low byte first. */
void append_crc(Bytes &frame);

Bytes make_read_request(std::uint8_t address, std::uint16_t reg);

/** The register value, or nothing if the reply is damaged or not from @p address. */
std::optional<std::uint16_t> parse_read_reply(const Bytes &reply, std::uint8_t address);

#endif
