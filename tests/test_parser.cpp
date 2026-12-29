// SPDX-License-Identifier: MIT
#include "frames.hpp"
#include "enl/pcap.h"

#include <cstring>
#include <gtest/gtest.h>

using frames::Bytes;

static enl_status parse(const Bytes &f, enl_packet &p) { return enl_parse(f.data(), f.size(), &p); }
static enl_status parse(const Bytes &f)
{
    enl_packet p;
    return parse(f, p);
}

TEST(Checksum, Rfc1071Example)
{
    const std::uint8_t d[] = {0x00, 0x01, 0xf2, 0x03, 0xf4, 0xf5, 0xf6, 0xf7};
    EXPECT_EQ(enl_checksum(d, sizeof(d)), static_cast<std::uint16_t>(~0xddf2));
}

TEST(Checksum, OddLengthPadsLowByte)
{
    const std::uint8_t d[] = {0x12, 0x34, 0x56};
    EXPECT_EQ(enl_checksum(d, 3), static_cast<std::uint16_t>(~(0x1234 + 0x5600)));
}

TEST(Parser, DecodesEveryProtocolOnBothStacks)
{
    for (std::uint8_t proto : {6, 17, 1}) {
        enl_packet p;
        ASSERT_EQ(parse(frames::ipv4(proto), p), ENL_OK) << int(proto);
        EXPECT_EQ(p.ip_version, 4);
        EXPECT_EQ(p.ip_proto, proto);
        EXPECT_EQ(p.payload_len, 3u);
    }
    for (std::uint8_t proto : {6, 17, 58}) {
        enl_packet p;
        ASSERT_EQ(parse(frames::ipv6(proto), p), ENL_OK) << int(proto);
        EXPECT_EQ(p.ip_version, 6);
        EXPECT_EQ(p.payload_len, 3u);
    }
}

TEST(Parser, PortsAreHostOrder)
{
    enl_packet p;
    ASSERT_EQ(parse(frames::ipv4(6), p), ENL_OK);
    EXPECT_EQ(p.src_port, 40000);
    EXPECT_EQ(p.dst_port, 7000);
    EXPECT_EQ(p.tcp_flags, 0x02);
}

// Every possible truncation of a valid frame must fail cleanly. Run under ASan.
TEST(Parser, EveryTruncationIsRejected)
{
    for (const Bytes &full : {frames::ipv4(6), frames::ipv4(17), frames::ipv6(6), frames::ipv6(58)}) {
        for (std::size_t n = 0; n < full.size(); ++n) {
            const Bytes cut(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(n));
            enl_packet p;
            EXPECT_NE(enl_parse(cut.data(), cut.size(), &p), ENL_OK) << n;
        }
    }
}

TEST(Parser, EthernetPaddingIsNotPayload)
{
    Bytes f = frames::ipv4(17);
    f.resize(60, 0);
    enl_packet p;
    ASSERT_EQ(parse(f, p), ENL_OK);
    EXPECT_EQ(p.payload_len, 3u);
}

TEST(Parser, RejectsLyingLengths)
{
    Bytes f = frames::ipv4(6);
    frames::put16(f, 16, 0xFFFF); // total_length past the buffer
    EXPECT_EQ(parse(f), ENL_E_TRUNCATED);
    f = frames::ipv4(6);
    f[14] = 0x44; // IHL 16 bytes
    EXPECT_EQ(parse(f), ENL_E_BAD_LENGTH);
    f = frames::ipv4(6);
    f[34 + 12] = 0xF0; // TCP data offset 60 with 23 bytes of segment
    EXPECT_EQ(parse(f), ENL_E_BAD_LENGTH);
    f = frames::ipv4(17);
    frames::put16(f, 34 + 4, 7); // UDP length below its own header
    EXPECT_EQ(parse(f), ENL_E_BAD_LENGTH);
    f = frames::ipv6(17);
    frames::put16(f, 18, 4000);
    EXPECT_EQ(parse(f), ENL_E_TRUNCATED);
}

TEST(Parser, RejectsCorruption)
{
    Bytes f = frames::ipv4(6);
    f[22] ^= 1; // TTL changed, IP checksum stale
    EXPECT_EQ(parse(f), ENL_E_BAD_CHECKSUM);
    f = frames::ipv4(17);
    f.back() ^= 1;
    EXPECT_EQ(parse(f), ENL_E_BAD_CHECKSUM);
    f = frames::ipv6(6);
    f[14 + 8] ^= 1; // source address is covered by the pseudo-header
    EXPECT_EQ(parse(f), ENL_E_BAD_CHECKSUM);
    f = frames::ipv4(6);
    f[14] = 0x65;
    EXPECT_EQ(parse(f), ENL_E_BAD_VERSION);
}

TEST(Parser, UdpZeroChecksumOnlyValidOnIpv4)
{
    Bytes f = frames::ipv4(17);
    frames::put16(f, 40, 0);
    EXPECT_EQ(parse(f), ENL_OK);
    f = frames::ipv6(17);
    frames::put16(f, 60, 0);
    EXPECT_EQ(parse(f), ENL_E_BAD_CHECKSUM);
}

TEST(Parser, LaterFragmentHasNoL4)
{
    Bytes f = frames::ipv4(17);
    frames::put16(f, 20, 0x0010);
    frames::put16(f, 24, 0);
    frames::put16(f, 24, enl_checksum(&f[14], 20));
    enl_packet p;
    EXPECT_EQ(parse(f, p), ENL_E_FRAGMENT);
    EXPECT_EQ(p.src_port, 0);
}

TEST(Parser, Ipv6ExtensionHeaderThatOverrunsIsRejected)
{
    Bytes f = frames::ipv6(6);
    f[20] = 0;  // next header: hop-by-hop
    f[55] = 40; // claims 328 bytes
    EXPECT_EQ(parse(f), ENL_E_BAD_LENGTH);
}

TEST(Parser, VlanTag)
{
    Bytes f = frames::ipv4(17);
    const Bytes tag = {0x81, 0x00, 0x00, 0x2a};
    f.insert(f.begin() + 12, tag.begin(), tag.end());
    enl_packet p;
    ASSERT_EQ(parse(f, p), ENL_OK);
    EXPECT_EQ(p.vlan_id, 42);
}

TEST(Parser, NullAndUnknown)
{
    enl_packet p;
    EXPECT_EQ(enl_parse(nullptr, 100, &p), ENL_E_TRUNCATED);
    Bytes f = frames::ipv4(6);
    frames::put16(f, 12, 0x0806);
    EXPECT_EQ(parse(f), ENL_E_UNSUPPORTED);
}

TEST(Pcap, RejectsOversizedRecordAndBadMagic)
{
    FILE *f = tmpfile();
    std::uint8_t h[24] = {0xd4, 0xc3, 0xb2, 0xa1};
    h[20] = 1;
    fwrite(h, 1, sizeof(h), f);
    std::uint8_t rec[16] = {0};
    rec[8] = 0xff;
    rec[9] = 0xff; // 65535 bytes into a 64 byte buffer
    fwrite(rec, 1, sizeof(rec), f);
    rewind(f);
    enl_pcap pc;
    ASSERT_EQ(enl_pcap_open(&pc, f), 0);
    std::uint8_t buf[64];
    std::size_t len;
    EXPECT_EQ(enl_pcap_next(&pc, buf, sizeof(buf), &len), -1);
    rewind(f);
    fputc(0, f);
    rewind(f);
    EXPECT_EQ(enl_pcap_open(&pc, f), -1);
    fclose(f);
}
