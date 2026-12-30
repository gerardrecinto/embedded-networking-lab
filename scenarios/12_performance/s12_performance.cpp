// SPDX-License-Identifier: MIT
// Field report: "throughput collapses as more peers connect".
// Bug: per-packet flow lookup is a linear scan. perf points at it at once.
// usage: s12_performance bug|fix
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

int main(int argc, char **argv)
{
    const bool fix = argc > 1 && std::strcmp(argv[1], "fix") == 0;
    constexpr std::uint32_t kFlows = 20000, kPackets = 100000;
    std::vector<std::pair<std::uint32_t, std::uint64_t>> list;
    std::unordered_map<std::uint32_t, std::uint64_t> map;
    for (std::uint32_t i = 0; i < kFlows; ++i) {
        list.emplace_back(i, 0);
        map.emplace(i, 0);
    }
    const auto t0 = std::chrono::steady_clock::now();
    std::uint32_t id = 1;
    std::uint64_t hits = 0;
    for (std::uint32_t i = 0; i < kPackets; ++i) {
        id = (id * 48271u) % kFlows + 1;
        const std::uint32_t key = id % kFlows;
        if (fix) {
            hits += ++map[key] > 0;
        } else {
            auto it = std::find_if(list.begin(), list.end(), [&](auto &f) { return f.first == key; });
            hits += ++it->second > 0;
        }
    }
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / kPackets;
    std::printf("mode=%s flows=%u packets=%llu ns_per_packet=%.0f\n", fix ? "fix" : "bug", kFlows,
                static_cast<unsigned long long>(hits), ns);
    return 0;
}
