/**
 * @file alloc_count.cpp
 * @brief See alloc_count.hpp. READ-ONLY part of the kit.
 *
 * Live blocks are kept in a static hash table whose keys are bit-inverted addresses, so the
 * table itself never looks like a reference to a leak checker.
 */
#include "alloc_count.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

constexpr std::size_t kSlots = std::size_t{1} << 17;

struct Entry {
    std::uintptr_t hidden; // ~address, 0 = empty
    std::size_t size;
    unsigned long serial;
};

Entry table[kSlots];
std::size_t blocks;
std::size_t bytes;
unsigned long serials;

std::size_t home(std::uintptr_t hidden)
{
    return static_cast<std::size_t>((~hidden >> 4) * 2654435761u) & (kSlots - 1);
}

void record(void *ptr, std::size_t size)
{
    if (blocks >= kSlots - 1) {
        std::fputs("alloc_count: table full\n", stderr);
        std::abort();
    }
    const std::uintptr_t hidden = ~reinterpret_cast<std::uintptr_t>(ptr);
    std::size_t i = home(hidden);
    while (table[i].hidden != 0) {
        i = (i + 1) & (kSlots - 1);
    }
    table[i] = Entry{hidden, size, ++serials};
    ++blocks;
    bytes += size;
    static const char *wanted = std::getenv("ALLOC_BREAK_SERIAL");
    if (wanted != nullptr && std::strtoul(wanted, nullptr, 10) == serials) {
        alloc_count_breakpoint();
    }
}

void forget(void *ptr)
{
    const std::uintptr_t hidden = ~reinterpret_cast<std::uintptr_t>(ptr);
    std::size_t i = home(hidden);
    while (table[i].hidden != hidden) {
        if (table[i].hidden == 0) {
            std::fputs("alloc_count: delete of a block that is not live\n", stderr);
            std::abort();
        }
        i = (i + 1) & (kSlots - 1);
    }
    --blocks;
    bytes -= table[i].size;
    // Linear-probing removal: move later members of the cluster back into the hole.
    for (std::size_t j = (i + 1) & (kSlots - 1); table[j].hidden != 0;
         j = (j + 1) & (kSlots - 1)) {
        const std::size_t h = home(table[j].hidden);
        if (((j - h) & (kSlots - 1)) >= ((j - i) & (kSlots - 1))) {
            table[i] = table[j];
            i = j;
        }
    }
    table[i] = Entry{};
}

void *allocate(std::size_t size) noexcept
{
    void *ptr = std::malloc(size != 0 ? size : 1);
    if (ptr != nullptr) {
        record(ptr, size);
    }
    return ptr;
}

void release(void *ptr) noexcept
{
    if (ptr != nullptr) {
        forget(ptr);
        std::free(ptr);
    }
}

} // namespace

namespace alloc_count {
std::size_t live_blocks() noexcept { return blocks; }
std::size_t live_bytes() noexcept { return bytes; }
unsigned long total_allocations() noexcept { return serials; }
} // namespace alloc_count

extern "C" void alloc_count_dump()
{
    std::printf("alloc_count: %zu live block(s), %zu byte(s)\n", blocks, bytes);
    // oldest first; serial numbers are unique, so a simple repeated minimum is enough
    unsigned long last = 0;
    for (std::size_t n = 0; n < blocks && n < 40; ++n) {
        const Entry *best = nullptr;
        for (const Entry &e : table) {
            if (e.hidden != 0 && e.serial > last && (best == nullptr || e.serial < best->serial)) {
                best = &e;
            }
        }
        if (best == nullptr) {
            break;
        }
        last = best->serial;
        std::printf("  #%-6lu %5zu bytes at %p\n", best->serial, best->size,
                    reinterpret_cast<void *>(~best->hidden));
    }
    std::fflush(stdout);
}

extern "C" void alloc_count_breakpoint()
{
    static volatile int hits;
    hits = hits + 1;
}

void *operator new(std::size_t size)
{
    void *ptr = allocate(size);
    if (ptr == nullptr) {
        throw std::bad_alloc();
    }
    return ptr;
}
void *operator new[](std::size_t size) { return ::operator new(size); }
void *operator new(std::size_t size, const std::nothrow_t &) noexcept { return allocate(size); }
void *operator new[](std::size_t size, const std::nothrow_t &) noexcept { return allocate(size); }
void operator delete(void *ptr) noexcept { release(ptr); }
void operator delete[](void *ptr) noexcept { release(ptr); }
void operator delete(void *ptr, std::size_t) noexcept { release(ptr); }
void operator delete[](void *ptr, std::size_t) noexcept { release(ptr); }
void operator delete(void *ptr, const std::nothrow_t &) noexcept { release(ptr); }
void operator delete[](void *ptr, const std::nothrow_t &) noexcept { release(ptr); }
