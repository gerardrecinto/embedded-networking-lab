// SPDX-License-Identifier: MIT
// Builds valid frames so each test breaks exactly one thing.
#pragma once
#include "enl/packet.h"
#include <cstdint>
#include <vector>

namespace frames {
using Bytes = std::vector<std::uint8_t>;

inline void put16(Bytes &b, std::size_t off, std::uint16_t v)
{
    b[off] = static_cast<std::uint8_t>(v >> 8);
    b[off + 1] = static_cast<std::uint8_t>(v);
}

inline void fix_l4(Bytes &f, std::size_t ip, std::size_t l4, bool v6, std::uint8_t proto)
{
    const std::size_t len = f.size() - l4;
    const std::size_t csum = l4 + (proto == 6 ? 16 : proto == 17 ? 6 : 2);
    put16(f, csum, 0);
    std::uint32_t s = 0;
    if (proto != 1) {
        s = enl_sum(&f[ip + (v6 ? 8 : 12)], v6 ? 32 : 8, 0);
        s += proto + static_cast<std::uint32_t>(len);
    }
    put16(f, csum, enl_fold(enl_sum(&f[l4], len, s)));
}

inline Bytes l4_header(std::uint8_t proto, const Bytes &payload)
{
    Bytes l4(proto == 6 ? 20 : 8, 0);
    if (proto == 6 || proto == 17) {
        put16(l4, 0, 40000);
        put16(l4, 2, 7000);
    }
    if (proto == 6) {
        l4[12] = 5 << 4;
        l4[13] = 0x02; // SYN
    }
    if (proto == 17)
        put16(l4, 4, static_cast<std::uint16_t>(8 + payload.size()));
    if (proto == 1)
        l4[0] = 8;
    if (proto == 58)
        l4[0] = 128;
    l4.insert(l4.end(), payload.begin(), payload.end());
    return l4;
}

inline Bytes ipv4(std::uint8_t proto, const Bytes &payload = {'h', 'i', '!'})
{
    Bytes f = {2, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 1, 0x08, 0x00,
               0x45, 0, 0, 0, 0, 1, 0x40, 0, 64, proto, 0, 0, 10, 0, 0, 1, 10, 0, 0, 2};
    const Bytes l4 = l4_header(proto, payload);
    f.insert(f.end(), l4.begin(), l4.end());
    put16(f, 16, static_cast<std::uint16_t>(f.size() - 14));
    put16(f, 24, enl_checksum(&f[14], 20));
    fix_l4(f, 14, 34, false, proto);
    return f;
}

inline Bytes ipv6(std::uint8_t proto, const Bytes &payload = {'h', 'i', '!'})
{
    Bytes f = {2, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 1, 0x86, 0xDD, 0x60, 0, 0, 0, 0, 0, proto, 64};
    for (int end : {1, 2}) {
        Bytes a(16, 0);
        a[0] = 0xfd;
        a[15] = static_cast<std::uint8_t>(end);
        f.insert(f.end(), a.begin(), a.end());
    }
    const Bytes l4 = l4_header(proto, payload);
    f.insert(f.end(), l4.begin(), l4.end());
    put16(f, 18, static_cast<std::uint16_t>(l4.size()));
    fix_l4(f, 14, 54, true, proto);
    return f;
}
} // namespace frames
