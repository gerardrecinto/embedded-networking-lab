// SPDX-License-Identifier: MIT
// Measures parser and queue throughput, TCP echo latency and reconnect time on
// loopback. Prints one JSON object. usage: bench
#include "enl/bounded_queue.hpp"
#include "enl/net.hpp"
#include "enl/packet.h"
#include "../tests/frames.hpp"

#include <algorithm>
#include <numeric>
#include <cstdio>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <poll.h>
#include <thread>

using clk = std::chrono::steady_clock;
using namespace std::chrono_literals;
static double secs(clk::time_point t) { return std::chrono::duration<double>(clk::now() - t).count(); }

static double parser_mpps(std::size_t payload)
{
    const auto f = frames::ipv4(17, frames::Bytes(payload, 0x5a));
    enl_packet p;
    std::uint64_t n = 0;
    const auto t = clk::now();
    while (secs(t) < 1.0)
        for (int i = 0; i < 1000; ++i, ++n)
            if (enl_parse(f.data(), f.size(), &p) != ENL_OK)
                std::abort();
    return static_cast<double>(n) / secs(t) / 1e6;
}

struct Q { double mops; double drop_pct; };
static Q queue_run(std::size_t cap)
{
    constexpr int kN = 500000;
    enl::BoundedQueue<int> q(cap);
    std::thread c([&] { while (q.pop()) {} });
    const auto t = clk::now();
    for (int i = 0; i < kN; ++i)
        q.try_push(i);
    q.close();
    c.join();
    return {kN / secs(t) / 1e6, 100.0 * static_cast<double>(q.dropped()) / kN};
}

static bool echo(int fd)
{
    char b[64] = {};
    if (send(fd, b, sizeof(b), 0) != static_cast<ssize_t>(sizeof(b)))
        return false;
    for (std::size_t got = 0; got < sizeof(b);) {
        ssize_t r = recv(fd, b + got, sizeof(b) - got, 0);
        if (r > 0) got += static_cast<std::size_t>(r);
        else if (r < 0 && errno == EAGAIN) { pollfd p{fd, POLLIN, 0}; if (poll(&p, 1, 2000) <= 0) return false; }
        else return false;
    }
    return true;
}

int main()
{
    std::printf("{\n");
    std::printf("  \"parser_mpps\": {\"64\": %.2f, \"512\": %.2f, \"1400\": %.2f},\n",
                parser_mpps(22), parser_mpps(470), parser_mpps(1358));
    std::printf("  \"queue\": {");
    const char *sep = "";
    for (std::size_t cap : {16, 256, 4096}) {
        const Q q = queue_run(cap);
        std::printf("%s\"%zu\": {\"mops\": %.2f, \"drop_pct\": %.1f}", sep, cap, q.mops, q.drop_pct);
        sep = ", ";
    }
    std::printf("},\n");

    auto tcp = enl::listen_tcp(0), udp = enl::bind_udp(0);
    enl::UniqueFd stop(eventfd(0, 0));
    const auto port = enl::local_port(tcp.get());
    std::thread srv([&] { enl::serve_echo(tcp.get(), udp.get(), stop.get()); });
    int err = 0;
    auto c = enl::connect_tcp("127.0.0.1", port, 1000ms, err);
    constexpr int kSamples = 20000;
    std::vector<double> us(kSamples);
    for (double &v : us) {
        const auto t = clk::now();
        if (!echo(c.get()))
            return 1;
        v = secs(t) * 1e6;
    }
    std::sort(us.begin(), us.end());
    std::printf("  \"tcp_echo_us\": {\"samples\": %d, \"rps\": %.0f, \"p50\": %.1f, \"p90\": %.1f, \"p95\": %.1f, \"p99\": %.1f, \"p999\": %.1f},\n",
                kSamples, kSamples * 1e6 / std::accumulate(us.begin(), us.end(), 0.0), us[kSamples / 2], us[kSamples * 9 / 10],
                us[kSamples * 95 / 100], us[kSamples * 99 / 100], us[kSamples * 999 / 1000]);
    std::vector<double> rec(200);
    for (double &v : rec) {
        c.reset();
        const auto t = clk::now();
        c = enl::connect_tcp("127.0.0.1", port, 1000ms, err);
        if (!c || !echo(c.get()))
            return 1;
        v = secs(t) * 1e6;
    }
    std::sort(rec.begin(), rec.end());
    std::printf("  \"reconnect_us\": {\"samples\": 200, \"rps\": %.0f, \"p50\": %.1f, \"p95\": %.1f, \"p99\": %.1f},\n",
                200 * 1e6 / std::accumulate(rec.begin(), rec.end(), 0.0), rec[100], rec[190], rec[198]);
    c.reset();
    const std::uint64_t one = 1;
    if (write(stop.get(), &one, sizeof(one)) != 8)
        return 1;
    srv.join();
    rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    std::printf("  \"cpu_seconds\": %.2f,\n  \"max_rss_kb\": %ld\n}\n",
                ru.ru_utime.tv_sec + ru.ru_stime.tv_sec + (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6, ru.ru_maxrss);
}
