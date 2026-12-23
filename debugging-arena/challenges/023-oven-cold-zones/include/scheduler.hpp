/// @file scheduler.hpp
/// @brief Cooperative periodic-task scheduler driven by simulated time.
///
/// The firmware calls advance() from its 1 ms tick; the PC simulator and the tests call it
/// with whatever step they like. Tasks run on the caller's thread, one at a time, in order
/// of their due time (ties: the task registered first runs first).
#ifndef OVEN_SCHEDULER_HPP
#define OVEN_SCHEDULER_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

class Scheduler {
public:
    using TaskId = std::uint32_t;
    using Millis = std::chrono::milliseconds;

    /// Value that never names a task.
    static constexpr TaskId kNoTask = 0;

    /// Register @p fn to run every @p period, for the first time one period from now.
    /// @return an id for cancel(); never kNoTask.
    TaskId every(Millis period, std::function<void()> fn);

    /// Remove a task. Unknown ids and kNoTask are ignored. Safe to call from inside a task,
    /// including the task being cancelled.
    void cancel(TaskId id) noexcept;

    /// Move simulated time forward by @p dt and run everything that becomes due.
    void advance(Millis dt);

    /// Number of registered tasks.
    std::size_t task_count() const noexcept { return tasks_.size(); }

    /// Simulated time since construction.
    Millis now() const noexcept { return now_; }

private:
    struct Task {
        TaskId id;
        Millis period;
        Millis next_due;
        std::function<void()> fn;
    };

    std::vector<Task> tasks_;
    Millis now_{0};
    TaskId next_id_{1};
};

#endif // OVEN_SCHEDULER_HPP
