// SPDX-License-Identifier: MIT
// Field report: "the peer drops our packets, but only some of them".
// Bug: the checksum ignores the last byte of odd-length data.
// usage: s08_checksum bug|fix   (exit 0 when the receiver accepts every datagram)
#include "enl/packet.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static std::uint16_t buggy_checksum(const std::uint8_t *d, std::size_t len)
{
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i + 1 < len; i += 2) // the odd byte is never added
        sum += enl_be16(d + i);
    return enl_fold(sum);
}

int main(int argc, char **argv)
{
    const bool fix = argc > 1 && std::strcmp(argv[1], "fix") == 0;
    int rejected = 0;
    for (std::size_t len = 2; len <= 33; ++len) {
        std::vector<std::uint8_t> d(len, 0xAB);
        d[0] = d[1] = 0; // checksum field
        const std::uint16_t c = fix ? enl_checksum(d.data(), len) : buggy_checksum(d.data(), len);
        d[0] = static_cast<std::uint8_t>(c >> 8);
        d[1] = static_cast<std::uint8_t>(c);
        if (enl_checksum(d.data(), len) != 0) { // what a correct receiver does
            std::printf("len=%zu rejected\n", len);
            ++rejected;
        }
    }
    std::printf("mode=%s datagrams=32 rejected=%d\n", fix ? "fix" : "bug", rejected);
    return rejected != 0;
}
