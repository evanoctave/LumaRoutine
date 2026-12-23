/**
 * @file site_sim.cpp
 * @brief Eight minutes of the meter room: four meters, each polled four times a second. The
 *        cable to meter 4 goes bad after the third minute. READ-ONLY.
 */
#include <cstdio>

#include "alloc_count.hpp"
#include "poller.hpp"
#include "sim_bus.hpp"

int main()
{
    EventLoop loop;
    SimBus bus(loop);
    for (std::uint8_t a = 1; a <= 4; ++a) {
        bus.set_device(a, SimBus::Line::good);
    }
    Poller poller(loop, bus);
    unsigned long values = 0;

    std::printf("minute  meter-4    values  failed  superseded  live-blocks  live-bytes\n");
    for (int tick = 0; tick < 8 * 240; ++tick) {
        if (tick == 3 * 240) {
            bus.set_device(4, SimBus::Line::silent);
        }
        for (std::uint8_t a = 1; a <= 4; ++a) {
            poller.read(a, 0x10, [&values](const ReadResult &r) { values += r.ok ? 1 : 0; });
        }
        loop.run_for(250);
        if (tick % 240 == 239) {
            std::printf("%6d  %-7s  %8lu  %6lu  %10lu  %11zu  %10zu\n", tick / 240 + 1,
                        tick >= 3 * 240 ? "bad" : "good", values, poller.stats().failed,
                        poller.stats().cancelled, alloc_count::live_blocks(),
                        alloc_count::live_bytes());
        }
    }
    return 0;
}
