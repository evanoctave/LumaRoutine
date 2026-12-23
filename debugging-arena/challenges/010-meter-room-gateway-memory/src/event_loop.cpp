/**
 * @file event_loop.cpp
 * @brief See event_loop.hpp. A task is taken out of the queue before it runs, so it may
 *        freely add or cancel timers.
 */
#include "event_loop.hpp"

EventLoop::TimerId EventLoop::call_after(std::uint32_t delay_ms, Task task)
{
    const TimerId id = next_id_++;
    const std::uint64_t due = now_ + delay_ms;
    queue_.emplace(std::make_pair(due, id), std::move(task));
    due_.emplace(id, due);
    return id;
}

bool EventLoop::cancel(TimerId id)
{
    const auto entry = due_.find(id);
    if (entry == due_.end()) {
        return false;
    }
    const auto node = queue_.extract({entry->second, id});
    due_.erase(entry);
    return true; // the task is destroyed here, when the queue is consistent again
}

void EventLoop::run_for(std::uint32_t ms)
{
    const std::uint64_t end = now_ + ms;
    while (!queue_.empty() && queue_.begin()->first.first <= end) {
        auto node = queue_.extract(queue_.begin());
        now_ = node.key().first;
        due_.erase(node.key().second);
        node.mapped()();
    }
    now_ = end;
}
