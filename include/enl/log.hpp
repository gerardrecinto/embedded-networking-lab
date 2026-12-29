// SPDX-License-Identifier: MIT
#pragma once
#include <cstdio>
#include <ctime>
#include <string>

namespace enl {

// One line per event, key=value, on stderr: greppable, no dependencies.
inline void log(const char *level, const char *event, const std::string &fields = {})
{
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    std::fprintf(stderr, "t=%lld.%03ld level=%s event=%s %s\n", static_cast<long long>(ts.tv_sec),
                 ts.tv_nsec / 1000000, level, event, fields.c_str());
}

} // namespace enl
