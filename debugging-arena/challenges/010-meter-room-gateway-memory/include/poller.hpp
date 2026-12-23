/**
 * @file poller.hpp
 * @brief Register reads over the bus, with reply timeout, retries and cancellation.
 *
 * Contract of read(): the completion is called exactly once, with the value or with a
 * failure after Policy::max_attempts tries -- unless the request is cancelled first. A
 * cancelled request never completes, and everything held on its behalf, the completion and
 * whatever it captured included, is released.
 *
 * A new read of a point (address, register) that is still outstanding supersedes the old
 * request: only the newest value is of interest.
 */
#ifndef METER_POLLER_HPP
#define METER_POLLER_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>

#include "bus.hpp"
#include "event_loop.hpp"

struct ReadResult {
    bool ok;
    std::uint16_t value;
    unsigned attempts;
};

class Poller {
public:
    using RequestId = std::uint64_t;
    using Completion = std::function<void(const ReadResult &)>;

    struct Policy {
        std::uint32_t reply_timeout_ms = 100;
        std::uint32_t backoff_ms = 50; ///< multiplied by the attempts made so far
        unsigned max_attempts = 3;
    };

    struct Stats {
        unsigned long ok = 0;
        unsigned long failed = 0;
        unsigned long cancelled = 0;
        unsigned long frames_sent = 0;
    };

    Poller(EventLoop &loop, Bus &bus) : Poller(loop, bus, Policy{}) {}
    Poller(EventLoop &loop, Bus &bus, Policy policy) : loop_(loop), bus_(bus), policy_(policy) {}
    ~Poller(); ///< cancels everything outstanding

    Poller(const Poller &) = delete;
    Poller &operator=(const Poller &) = delete;

    RequestId read(std::uint8_t address, std::uint16_t reg, Completion done);

    /** False if the request is unknown or already over. */
    bool cancel(RequestId id);

    /** Cancel every request for one device. Returns how many there were. */
    std::size_t forget_device(std::uint8_t address);

    std::size_t outstanding() const { return active_.size(); }
    const Stats &stats() const { return stats_; }

private:
    struct Request {
        RequestId id = 0;
        std::uint8_t address = 0;
        std::uint16_t reg = 0;
        unsigned attempts = 0;
        Bytes frame;
        Completion done;
        EventLoop::TimerId timer = 0;
        Bus::TransactionId transaction = 0;
    };
    using Attempt = std::shared_ptr<std::function<void()>>;

    void retry_or_fail(const std::shared_ptr<Request> &request, const Attempt &attempt);
    void finish(const std::shared_ptr<Request> &request, const ReadResult &result);

    EventLoop &loop_;
    Bus &bus_;
    Policy policy_;
    Stats stats_;
    std::map<RequestId, std::shared_ptr<Request>> active_;
    RequestId next_id_ = 1;
};

#endif
