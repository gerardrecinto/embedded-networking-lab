/* SPDX-License-Identifier: MIT */
/* Bounds-checked Ethernet/IPv4/IPv6/TCP/UDP/ICMP parser.
 * No allocation, no casts of wire bytes to structs (alignment and endian safe).
 * All multi-byte results are host order. Addresses stay in wire order. */
#ifndef ENL_PACKET_H
#define ENL_PACKET_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum enl_status {
    ENL_OK = 0,
    ENL_E_TRUNCATED,   /* buffer ends inside a header or declared length */
    ENL_E_BAD_LENGTH,  /* a length field contradicts the protocol */
    ENL_E_BAD_VERSION, /* IP version does not match the EtherType */
    ENL_E_BAD_CHECKSUM,
    ENL_E_UNSUPPORTED, /* EtherType or protocol we do not decode */
    ENL_E_FRAGMENT     /* non-first IP fragment: no L4 header to read */
};

struct enl_packet {
    uint8_t dst_mac[6], src_mac[6];
    uint16_t ethertype;
    int has_vlan;
    uint16_t vlan_id;

    uint8_t ip_version; /* 4 or 6, 0 if not IP */
    uint8_t ttl;        /* TTL or hop limit */
    uint8_t ip_proto;   /* final next-header */
    uint8_t src_ip[16], dst_ip[16];
    int fragmented;

    uint16_t src_port, dst_port;
    uint32_t tcp_seq, tcp_ack;
    uint8_t tcp_flags;
    uint8_t icmp_type, icmp_code;

    const uint8_t *payload;
    size_t payload_len;
};

/* Parse one Ethernet frame. Verifies the IPv4 header checksum and the
 * TCP/UDP/ICMP checksum when the frame is not fragmented. */
enum enl_status enl_parse(const uint8_t *buf, size_t len, struct enl_packet *out);

/* RFC 1071 ones-complement sum. enl_checksum() returns the value to store in
 * a header, in host order; over data that already holds it, the result is 0. */
uint32_t enl_sum(const uint8_t *data, size_t len, uint32_t sum);
uint16_t enl_fold(uint32_t sum);
uint16_t enl_checksum(const uint8_t *data, size_t len);

const char *enl_status_str(enum enl_status s);

static inline uint16_t enl_be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static inline uint32_t enl_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

#ifdef __cplusplus
}
#endif
#endif
