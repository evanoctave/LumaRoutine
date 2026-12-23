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

    start_attempt(request);
    return request->id;
}

// Send the frame, then wait for the reply or the timeout. Only the pending timer and the
// pending transaction own the request (besides active_): destroying them releases it, and
// no closure owns itself.
void Poller::start_attempt(const std::shared_ptr<Request> &request)
{
    ++request->attempts;
    ++stats_.frames_sent;
    request->transaction = bus_.send(request->frame, [this, request](const Bytes &reply) {
        loop_.cancel(request->timer);
        const auto value = parse_read_reply(reply, request->address);
        if (!value) {
            retry_or_fail(request);
            return;
        }
        finish(request, ReadResult{true, *value, request->attempts});
    });
    request->timer = loop_.call_after(policy_.reply_timeout_ms, [this, request] {
        bus_.abandon(request->transaction);
        retry_or_fail(request);
    });
}

void Poller::retry_or_fail(const std::shared_ptr<Request> &request)
{
    if (request->attempts < policy_.max_attempts) {
        const std::uint32_t pause = policy_.backoff_ms * request->attempts;
        request->timer = loop_.call_after(pause, [this, request] { start_attempt(request); });
        return;
    }
    finish(request, ReadResult{false, 0, request->attempts});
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
