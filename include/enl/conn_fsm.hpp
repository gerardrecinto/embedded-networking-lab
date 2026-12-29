// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <chrono>

namespace enl {

enum class ConnState { Idle, Connecting, Connected, Backoff, Failed };
enum class ConnEvent { Start, ConnectOk, ConnectError, Timeout, PeerClosed, LinkDown, LinkUp, BackoffExpired };

struct RetryPolicy {
    std::chrono::milliseconds connect_timeout{1000};
    std::chrono::milliseconds backoff_initial{100};
    std::chrono::milliseconds backoff_max{2000};
    int max_attempts = 0; // 0 = retry forever
};

// Pure state machine: no sockets, no clock. The caller does the I/O, which
// makes every transition unit testable.
class ConnFsm {
public:
    explicit ConnFsm(RetryPolicy p = {}) : policy_(p), backoff_(p.backoff_initial) {}

    ConnState on(ConnEvent e)
    {
        switch (e) {
        case ConnEvent::Start:
            if (state_ == ConnState::Idle || state_ == ConnState::Failed) {
                attempts_ = 0;
                backoff_ = policy_.backoff_initial;
                connect();
            }
            break;
        case ConnEvent::ConnectOk:
            if (state_ == ConnState::Connecting) {
                state_ = ConnState::Connected;
                attempts_ = 0;
                backoff_ = policy_.backoff_initial;
            }
            break;
        case ConnEvent::ConnectError:
        case ConnEvent::Timeout:
            if (state_ == ConnState::Connecting)
                fail();
            break;
        case ConnEvent::PeerClosed:
            if (state_ == ConnState::Connected)
                fail();
            break;
        case ConnEvent::LinkDown:
            if (state_ != ConnState::Idle && state_ != ConnState::Failed)
                state_ = ConnState::Backoff;
            break;
        case ConnEvent::LinkUp: // do not sit out a long backoff once the link is back
            if (state_ == ConnState::Backoff) {
                backoff_ = policy_.backoff_initial;
                attempts_ = 0;
                connect();
            }
            break;
        case ConnEvent::BackoffExpired:
            if (state_ == ConnState::Backoff)
                connect();
            break;
        }
        return state_;
    }

    // Delay to wait in Backoff; doubles up to the cap after each call.
    std::chrono::milliseconds take_backoff()
    {
        auto d = backoff_;
        backoff_ = std::min(backoff_ * 2, policy_.backoff_max);
        return d;
    }

    ConnState state() const { return state_; }
    int attempts() const { return attempts_; }
    const RetryPolicy &policy() const { return policy_; }

private:
    void connect()
    {
        ++attempts_;
        state_ = ConnState::Connecting;
    }
    void fail()
    {
        state_ = (policy_.max_attempts && attempts_ >= policy_.max_attempts) ? ConnState::Failed
                                                                            : ConnState::Backoff;
    }

    RetryPolicy policy_;
    std::chrono::milliseconds backoff_;
    ConnState state_ = ConnState::Idle;
    int attempts_ = 0;
};

inline const char *to_string(ConnState s)
{
    switch (s) {
    case ConnState::Idle: return "idle";
    case ConnState::Connecting: return "connecting";
    case ConnState::Connected: return "connected";
    case ConnState::Backoff: return "backoff";
    case ConnState::Failed: return "failed";
    }
    return "?";
}

} // namespace enl
