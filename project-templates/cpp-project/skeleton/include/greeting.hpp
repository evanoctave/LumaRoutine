/**
 * @file greeting.hpp
 * @brief Builds the greeting text that the program prints.
 */
#pragma once

#include <string>
#include <string_view>

namespace greeting {

/**
 * @brief Return "Hello, <name>!".
 * @param name who to greet; empty means "world"
 */
[[nodiscard]] std::string greet(std::string_view name);

} // namespace greeting
