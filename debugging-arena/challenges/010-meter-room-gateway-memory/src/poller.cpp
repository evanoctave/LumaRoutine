/**
 * @file poller.cpp
 * @brief See poller.hpp.
 */
#include "poller.hpp"

#include <utility>

#include "frame.hpp"

Poller::~Poller()
{
    while (!active_.empty()) {
        cancel(active_.begin()->first);
    }
}

Poller::RequestId Poller::read(std::uint8_t address, std::uint16_t reg, Completion done)
{
    for (const auto &[id, other] : active_) {
        if (other->address == address && other->reg == reg) {
            cancel(id);
            break;
        }
    }

    auto request = std::make_shared<Request>();
    request->id = next_id_++;
    request->address = address;
    request->reg = reg;
    request->frame = make_read_request(address, reg);
    request->done = std::move(done);
    active_.emplace(request->id, request);

    // One attempt: send the frame, then wait for the reply or the timeout. A retry simply
    // runs the same attempt again after a pause.
    auto attempt = std::make_shared<std::function<void()>>();
    *attempt = [this, request, attempt] {
        ++request->attempts;
        ++stats_.frames_sent;
        request->transaction =
            bus_.send(request->frame, [this, request, attempt](const Bytes &reply) {
                loop_.cancel(request->timer);
                const auto value = parse_read_reply(reply, request->address);
                if (!value) {
                    retry_or_fail(request, attempt);
                    return;
                }
                finish(request, ReadResult{true, *value, request->attempts});
                *attempt = nullptr;
            });
        request->timer = loop_.call_after(policy_.reply_timeout_ms, [this, request, attempt] {
            bus_.abandon(request->transaction);
            retry_or_fail(request, attempt);
        });
    };
    (*attempt)();
    return request->id;
}

void Poller::retry_or_fail(const std::shared_ptr<Request> &request, const Attempt &attempt)
{
    if (request->attempts < policy_.max_attempts) {
        const std::uint32_t pause = policy_.backoff_ms * request->attempts;
        request->timer = loop_.call_after(pause, [attempt] { (*attempt)(); });
        return;
    }
    finish(request, ReadResult{false, 0, request->attempts});
    *attempt = nullptr;
}

void Poller::finish(const std::shared_ptr<Request> &request, const ReadResult &result)
{
    Completion done = std::move(request->done);
    active_.erase(request->id);
    ++(result.ok ? stats_.ok : stats_.failed);
    if (done) {
        done(result);
    }
}

bool Poller::cancel(RequestId id)
{
    const auto found = active_.find(id);
    if (found == active_.end()) {
        return false;
    }
    const std::shared_ptr<Request> request = found->second;
    active_.erase(found);
    loop_.cancel(request->timer);       // the reply timeout, or the pause before a retry
    bus_.abandon(request->transaction); // the reply we were waiting for
    ++stats_.cancelled;
    return true;
}

std::size_t Poller::forget_device(std::uint8_t address)
{
    std::size_t count = 0;
    for (auto it = active_.begin(); it != active_.end();) {
        const RequestId id = it->first;
        const bool match = it->second->address == address;
        ++it; // cancel() erases the element
        if (match && cancel(id)) {
            ++count;
        }
    }
    return count;
}
