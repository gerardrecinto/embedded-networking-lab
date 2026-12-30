// SPDX-License-Identifier: MIT
// Field report: "packet counters drift and a buffer is processed twice".
// Bug: two producers share a ring head with no lock. ThreadSanitizer names both lines.
// usage: s09_queue_race bug|fix
#include "enl/bounded_queue.hpp"
#include <cstdio>
#include <cstring>
#include <thread>

constexpr int kEach = 2000;
static int ring[4 * kEach];
static int head = 0;

int main(int argc, char **argv)
{
    const bool fix = argc > 1 && std::strcmp(argv[1], "fix") == 0;
    enl::BoundedQueue<int> q(2 * kEach);
    auto producer = [&] {
        for (int i = 0; i < kEach; ++i) {
            if (fix)
                q.try_push(1);
            else
                ring[head++] = 1; // unsynchronized read-modify-write
        }
    };
    std::thread a(producer), b(producer);
    a.join();
    b.join();
    const int stored = fix ? static_cast<int>(q.size()) : head;
    std::printf("mode=%s pushed=%d stored=%d\n", fix ? "fix" : "bug", 2 * kEach, stored);
    return stored != 2 * kEach;
}
