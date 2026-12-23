/**
 * @file test_poller.cpp
 * @brief Tests for the poller, through its public interface only. READ-ONLY: do not edit.
 */
#include <cstdio>
#include <memory>

#include "alloc_count.hpp"
#include "check.h"
#include "poller.hpp"
#include "sim_bus.hpp"

namespace {

struct Rig {
    EventLoop loop;
    SimBus bus{loop};
    Poller poller{loop, bus};
};

/* What a completion saw. `token` lets a test ask whether the completion still exists. */
struct Probe {
    int calls = 0;
    ReadResult last{};
    std::shared_ptr<int> token = std::make_shared<int>(0);

    Poller::Completion completion()
    {
        return [this, keep = token](const ReadResult &r) {
            ++calls;
            last = r;
        };
    }
};

void test_reads_retries_and_failures()
{
    Rig rig;
    rig.bus.set_device(1, SimBus::Line::good);
    rig.bus.set_device(2, SimBus::Line::noisy_once);
    rig.bus.set_device(3, SimBus::Line::silent);
    Probe a, b, c;
    rig.poller.read(1, 7, a.completion());
    rig.poller.read(2, 8, b.completion());
    rig.poller.read(3, 9, c.completion());
    rig.loop.run_for(5000);

    CHECK_EQ(1, a.calls);
    CHECK(a.last.ok);
    CHECK_EQ(1007, a.last.value);
    CHECK_EQ(1, b.calls);
    CHECK(b.last.ok);
    CHECK_EQ(2008, b.last.value);
    CHECK_EQ(2, b.last.attempts);
    CHECK_EQ(1, c.calls);
    CHECK(!c.last.ok);
    CHECK_EQ(3, c.last.attempts);
    CHECK_EQ(0, rig.poller.outstanding());
    CHECK_EQ(1, a.token.use_count());
    CHECK_EQ(1, b.token.use_count());
    CHECK_EQ(1, c.token.use_count());
}

/* Cancel while the first reply is awaited (t = 10 ms), during the pause before a retry
 * (t = 120 ms) and while a retry is in flight (t = 160 ms). */
void test_cancel_releases_the_completion()
{
    for (std::uint32_t when : {10u, 120u, 160u}) {
        Rig rig;
        rig.bus.set_device(5, SimBus::Line::silent);
        Probe p;
        const auto id = rig.poller.read(5, 1, p.completion());
        rig.loop.run_for(when);
        CHECK(rig.poller.cancel(id));
        CHECK(!rig.poller.cancel(id));
        CHECK_EQ(0, rig.loop.pending());
        CHECK_EQ(0, rig.bus.waiting());
        if (p.token.use_count() != 1) {
            printf("    cancelled at t=%u ms: the completion is still alive\n",
                   static_cast<unsigned>(when));
        }
        CHECK_EQ(1, p.token.use_count());
        rig.loop.run_for(2000);
        CHECK_EQ(0, p.calls);
    }
}

void test_supersede_and_forget()
{
    Rig rig;
    rig.bus.set_device(6, SimBus::Line::silent);
    Probe old_one, new_one, other;
    rig.poller.read(6, 1, old_one.completion());
    rig.loop.run_for(130);
    rig.bus.set_device(6, SimBus::Line::good);
    rig.poller.read(6, 1, new_one.completion());
    CHECK_EQ(1, rig.poller.outstanding());
    CHECK_EQ(1, old_one.token.use_count());
    rig.loop.run_for(1000);
    CHECK_EQ(0, old_one.calls);
    CHECK_EQ(1, new_one.calls);
    CHECK_EQ(6001, new_one.last.value);

    rig.bus.set_device(6, SimBus::Line::silent);
    rig.poller.read(6, 2, other.completion());
    rig.poller.read(6, 3, other.completion());
    CHECK_EQ(2, rig.poller.forget_device(6));
    CHECK_EQ(0, rig.poller.outstanding());
    CHECK_EQ(1, other.token.use_count());
}

void test_completion_may_start_the_next_read()
{
    Rig rig;
    rig.bus.set_device(1, SimBus::Line::good);
    struct Chain {
        Poller &poller;
        int left;
        void next()
        {
            poller.read(1, 4, [this](const ReadResult &) {
                if (--left > 0) {
                    next();
                }
            });
        }
    } chain{rig.poller, 50};
    chain.next();
    rig.loop.run_for(10000);
    CHECK_EQ(0, chain.left);
    CHECK_EQ(50, rig.poller.stats().ok);
}

/* One bad line for a long time: once the bus is quiet again the heap must be where it was. */
void test_long_run_with_a_bad_line()
{
    Rig rig;
    rig.bus.set_device(1, SimBus::Line::good);
    rig.bus.set_device(2, SimBus::Line::silent);
    rig.bus.set_device(3, SimBus::Line::noisy);
    unsigned long values = 0;
    auto round = [&] {
        for (std::uint8_t a = 1; a <= 3; ++a) {
            rig.poller.read(a, 0x10, [&values](const ReadResult &r) { values += r.ok ? 1 : 0; });
        }
        rig.loop.run_for(200);
    };
    auto quiet = [&] {
        rig.loop.run_for(5000);
        CHECK_EQ(0, rig.poller.outstanding());
    };
    round();
    quiet();
    const std::size_t idle = alloc_count::live_blocks();
    for (int i = 0; i < 1000; ++i) {
        round();
    }
    quiet();
    CHECK_EQ(1001, values);
    if (alloc_count::live_blocks() != idle) {
        printf("    %zu block(s) more than before, with nothing outstanding\n",
               alloc_count::live_blocks() - idle);
    }
    CHECK_EQ(idle, alloc_count::live_blocks());
}

void test_shutdown_with_requests_in_flight()
{
    const std::size_t before = alloc_count::live_blocks();
    {
        Rig rig;
        rig.bus.set_device(1, SimBus::Line::silent);
        for (std::uint16_t reg = 0; reg < 20; ++reg) {
            rig.poller.read(1, reg, [](const ReadResult &) {});
        }
        rig.loop.run_for(120);
    }
    CHECK_EQ(before, alloc_count::live_blocks());
}

} // namespace

int main()
{
    RUN(test_reads_retries_and_failures);
    RUN(test_cancel_releases_the_completion);
    RUN(test_supersede_and_forget);
    RUN(test_completion_may_start_the_next_read);
    RUN(test_long_run_with_a_bad_line);
    RUN(test_shutdown_with_requests_in_flight);
    return check_report();
}
