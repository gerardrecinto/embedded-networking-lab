// SPDX-License-Identifier: MIT
// Keeps one TCP connection alive with timeout, backoff and recovery.
// usage: connectd host port [--count N] [--interval-ms N] [--max-attempts N] [--timeout-ms N]
// Exit 0 after N good round trips, 2 if it gives up.
#include "enl/conn_fsm.hpp"
#include "enl/log.hpp"
#include "enl/net.hpp"

#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <thread>

using namespace std::chrono_literals;

int main(int argc, char **argv)
try {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s host port [--count N] [--interval-ms N] [--max-attempts N] [--timeout-ms N]\n", argv[0]);
        return 64;
    }
    const std::string host = argv[1];
    const auto port = static_cast<std::uint16_t>(std::stoi(argv[2]));
    long count = 5, interval = 200;
    enl::RetryPolicy policy;
    for (int i = 3; i + 1 < argc; i += 2) {
        const std::string k = argv[i];
        const long v = std::stol(argv[i + 1]);
        if (k == "--count") count = v;
        else if (k == "--interval-ms") interval = v;
        else if (k == "--max-attempts") policy.max_attempts = static_cast<int>(v);
        else if (k == "--timeout-ms") policy.connect_timeout = std::chrono::milliseconds(v);
        else { std::fprintf(stderr, "unknown option %s\n", k.c_str()); return 64; }
    }

    enl::ConnFsm fsm(policy);
    enl::UniqueFd sock;
    long ok = 0;
    fsm.on(enl::ConnEvent::Start);
    while (ok < count) {
        switch (fsm.state()) {
        case enl::ConnState::Connecting: {
            int err = 0;
            sock = enl::connect_tcp(host, port, policy.connect_timeout, err);
            if (sock) {
                enl::log("info", "connected", "attempt=" + std::to_string(fsm.attempts()));
                fsm.on(enl::ConnEvent::ConnectOk);
            } else {
                enl::log("warn", "connect_failed",
                         "attempt=" + std::to_string(fsm.attempts()) + " error=\"" + std::strerror(err) + "\"");
                fsm.on(err == ETIMEDOUT ? enl::ConnEvent::Timeout : enl::ConnEvent::ConnectError);
            }
            break;
        }
        case enl::ConnState::Connected: {
            const char msg[] = "ping";
            char reply[sizeof(msg)];
            std::size_t got = 0;
            bool good = ::send(sock.get(), msg, sizeof(msg), MSG_NOSIGNAL) == static_cast<ssize_t>(sizeof(msg));
            // TCP is a byte stream: read until the whole reply is in
            while (good && got < sizeof(msg)) {
                pollfd p{sock.get(), POLLIN, 0};
                if (::poll(&p, 1, static_cast<int>(policy.connect_timeout.count())) <= 0) {
                    good = false;
                    break;
                }
                ssize_t r = ::recv(sock.get(), reply + got, sizeof(msg) - got, 0);
                if (r <= 0)
                    good = false;
                else
                    got += static_cast<std::size_t>(r);
            }
            if (good) {
                enl::log("info", "echo_ok", "seq=" + std::to_string(++ok));
                std::this_thread::sleep_for(std::chrono::milliseconds(interval));
            } else {
                enl::log("warn", "peer_lost");
                sock.reset();
                fsm.on(enl::ConnEvent::PeerClosed);
            }
            break;
        }
        case enl::ConnState::Backoff: {
            const auto d = fsm.take_backoff();
            enl::log("info", "backoff", "ms=" + std::to_string(d.count()));
            std::this_thread::sleep_for(d);
            fsm.on(enl::ConnEvent::BackoffExpired);
            break;
        }
        default:
            enl::log("error", "gave_up", "attempts=" + std::to_string(fsm.attempts()));
            return 2;
        }
    }
    return 0;
} catch (const std::exception &e) {
    enl::log("error", "fatal", e.what());
    return 1;
}
