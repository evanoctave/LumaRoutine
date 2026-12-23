#include "scheduler.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

Scheduler::TaskId Scheduler::every(Millis period, std::function<void()> fn)
{
    if (period <= Millis{0}) {
        throw std::invalid_argument("Scheduler::every: period must be positive");
    }
    if (!fn) {
        throw std::invalid_argument("Scheduler::every: empty task");
    }
    const TaskId id = next_id_++;
    tasks_.push_back(Task{id, period, now_ + period, std::move(fn)});
    return id;
}

void Scheduler::cancel(TaskId id) noexcept
{
    std::erase_if(tasks_, [id](const Task& task) { return task.id == id; });
}

void Scheduler::advance(Millis dt)
{
    const Millis target = now_ + dt;

    for (;;) {
        // Earliest due task; on a tie the one registered first (lowest id).
        auto due = tasks_.end();
        for (auto it = tasks_.begin(); it != tasks_.end(); ++it) {
            if (it->next_due > target) {
                continue;
            }
            if (due == tasks_.end() || it->next_due < due->next_due ||
                (it->next_due == due->next_due && it->id < due->id)) {
                due = it;
            }
        }
        if (due == tasks_.end()) {
            break;
        }

        now_ = due->next_due;
        due->next_due += due->period;
        // Run a copy: the task may cancel itself or register new tasks, and either one can
        // move or destroy the element `due` points at.
        const std::function<void()> fn = due->fn;
        fn();
    }
    now_ = target;
}
