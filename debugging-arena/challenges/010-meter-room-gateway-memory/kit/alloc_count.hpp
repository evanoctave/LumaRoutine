/**
 * @file alloc_count.hpp
 * @brief Counts every C++ heap block: replaces the global operator new and operator delete.
 *
 * Linking alloc_count.cpp into a program is enough; no source has to call it. The counters
 * let the tests prove that an operation gives back everything it took. The blocks still come
 * from malloc(), so AddressSanitizer, LeakSanitizer and Valgrind see them as usual.
 *
 * In a debugger:
 *   call alloc_count_dump()                 one line per live block: serial, size, address
 *   ALLOC_BREAK_SERIAL=<n> in the environment, breakpoint on alloc_count_breakpoint,
 *   then `bt` shows who allocates block n.
 *
 * Not thread-safe. Over-aligned allocations are not counted. READ-ONLY part of the kit.
 */
#ifndef KIT_ALLOC_COUNT_HPP
#define KIT_ALLOC_COUNT_HPP

#include <cstddef>

namespace alloc_count {

std::size_t live_blocks() noexcept;
std::size_t live_bytes() noexcept;
unsigned long total_allocations() noexcept;

} // namespace alloc_count

extern "C" void alloc_count_dump();
extern "C" void alloc_count_breakpoint();

#endif
