/**
 * @file event_loop.hpp
 * @brief Single-threaded timer loop running on simulated milliseconds.
 */
#ifndef METER_EVENT_LOOP_HPP
#define METER_EVENT_LOOP_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>

class EventLoop {
public:
    using TimerId = std::uint64_t;
    using Task = std::function<void()>;

    /** Run @p task once, @p delay_ms from now. */
    TimerId call_after(std::uint32_t delay_ms, Task task);

    /** Cancel and destroy a pending task. False if it already ran or was cancelled. */
    bool cancel(TimerId id);

    /** Advance the clock by @p ms, running every task that falls due, in time order. */
    void run_for(std::uint32_t ms);

    std::uint64_t now() const { return now_; }
    std::size_t pending() const { return queue_.size(); }

private:
    std::map<std::pair<std::uint64_t, TimerId>, Task> queue_;
    std::map<TimerId, std::uint64_t> due_;
    std::uint64_t now_ = 0;
    TimerId next_id_ = 1;
};

#endif
