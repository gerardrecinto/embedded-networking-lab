// SPDX-License-Identifier: MIT
// Print link changes from rtnetlink. With --on-up CMD IFACE, run CMD each time
// IFACE regains carrier (the fix for scenario 10).
// usage: linkmon [--on-up IFACE CMD]
#include "enl/log.hpp"
#include "enl/netlink.hpp"

#include <cstdlib>
#include <cstring>
#include <map>
#include <sys/socket.h>

int main(int argc, char **argv)
try {
    const char *iface = nullptr, *cmd = nullptr;
    if (argc == 4 && std::strcmp(argv[1], "--on-up") == 0) {
        iface = argv[2];
        cmd = argv[3];
    }
    auto fd = enl::open_link_monitor();
    enl::log("info", "monitoring");
    std::map<int, bool> carrier;
    alignas(8) char buf[32768];
    for (;;) {
        const ssize_t n = ::recv(fd.get(), buf, sizeof(buf), 0);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == ENOBUFS) { // kernel dropped events: state may be stale
                enl::log("warn", "netlink_overrun");
                carrier.clear();
                continue;
            }
            throw std::system_error(errno, std::generic_category(), "recv");
        }
        for (const auto &e : enl::parse_link_events(buf, static_cast<std::size_t>(n))) {
            const bool now = e.carrier && !e.removed;
            const auto it = carrier.find(e.index);
            if (it != carrier.end() && it->second == now && !e.removed)
                continue; // flag churn, not a transition
            carrier[e.index] = now;
            enl::log("info", now ? "link_up" : "link_down", "if=" + e.name);
            if (now && iface && e.name == iface) {
                // cmd comes from our own command line, never from the network
                const int rc = std::system(cmd);
                enl::log(rc == 0 ? "info" : "error", "on_up", "rc=" + std::to_string(rc));
            }
        }
    }
} catch (const std::exception &e) {
    enl::log("error", "fatal", e.what());
    return 1;
}
