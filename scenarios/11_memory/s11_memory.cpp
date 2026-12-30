// SPDX-License-Identifier: MIT
// Field report: "daemon crashes after a malformed packet".
// Bug: copying the payload using IPv4 total_length without checking it against
// the bytes actually received. AddressSanitizer reports a heap-buffer-overflow.
// usage: s11_memory bug|fix
#include "enl/packet.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char **argv)
{
    const bool fix = argc > 1 && std::strcmp(argv[1], "fix") == 0;
    // 20 byte IPv4 header that claims 1500 bytes; only 24 were received
    const std::vector<std::uint8_t> rx = {0x45, 0, 0x05, 0xDC, 0, 1, 0, 0, 64, 17, 0, 0,
                                          10,   0, 0,    1,    10, 0, 0, 2, 'd', 'a', 't', 'a'};
    volatile std::size_t claimed = enl_be16(rx.data() + 2); // volatile: GCC would otherwise reject the bug at compile time
    const std::size_t total = claimed;
    if (fix && total > rx.size()) {
        std::printf("mode=fix dropped: total_length=%zu received=%zu\n", total, rx.size());
        return 0;
    }
    std::vector<std::uint8_t> payload(rx.begin(), rx.end());
    payload.resize(total);
    std::memcpy(payload.data(), rx.data() + 20, total - 20); // reads past rx
    std::printf("mode=bug copied %zu bytes from a %zu byte packet\n", total - 20, rx.size());
    return 1;
}
