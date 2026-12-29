// SPDX-License-Identifier: MIT
// Dual-stack TCP+UDP echo server on one epoll loop. usage: echod [port]
#include "enl/log.hpp"
#include "enl/net.hpp"

#include <csignal>
#include <sys/signalfd.h>

int main(int argc, char **argv)
try {
    const auto port = static_cast<std::uint16_t>(argc > 1 ? std::stoi(argv[1]) : 7000);
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigprocmask(SIG_BLOCK, &set, nullptr);
    auto stop = enl::check_fd(signalfd(-1, &set, SFD_CLOEXEC), "signalfd");
    auto tcp = enl::listen_tcp(port);
    auto udp = enl::bind_udp(port);
    enl::log("info", "listening", "port=" + std::to_string(port));
    enl::serve_echo(tcp.get(), udp.get(), stop.get());
    enl::log("info", "stopped");
    return 0;
} catch (const std::exception &e) {
    enl::log("error", "fatal", e.what());
    return 1;
}
