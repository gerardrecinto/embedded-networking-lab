// SPDX-License-Identifier: MIT
#pragma once
#include "enl/unique_fd.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace enl {

struct LinkEvent {
    int index = 0;
    std::string name;
    bool up = false;      // administratively up
    bool carrier = false; // IFF_LOWER_UP: the far end is there
    bool removed = false;
};

// Decode a buffer of rtnetlink messages. Separate from the socket so it can be
// tested and fuzzed with bytes we build ourselves.
std::vector<LinkEvent> parse_link_events(const void *buf, std::size_t len);

UniqueFd open_link_monitor();

} // namespace enl
