// SPDX-License-Identifier: MIT
// Decode a pcap with the parser in this repo. usage: pktdump file.pcap
// Capture without offloads (ethtool -K IF tx off) or checksums read as bad.
#include "enl/packet.h"
#include "enl/pcap.h"

#include <arpa/inet.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s file.pcap\n", argv[0]);
        return 64;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        perror(argv[1]);
        return 1;
    }
    struct enl_pcap pc;
    if (enl_pcap_open(&pc, f) != 0 || pc.linktype != 1) {
        fprintf(stderr, "%s: not an Ethernet pcap\n", argv[1]);
        fclose(f);
        return 1;
    }
    static uint8_t buf[262144];
    size_t len;
    unsigned long no = 0;
    int rc;
    while ((rc = enl_pcap_next(&pc, buf, sizeof(buf), &len)) == 1) {
        struct enl_packet p;
        enum enl_status s = enl_parse(buf, len, &p);
        printf("%lu len=%zu status=%s", ++no, len, enl_status_str(s));
        if (p.ip_version) {
            char a[INET6_ADDRSTRLEN], b[INET6_ADDRSTRLEN];
            int af = p.ip_version == 4 ? AF_INET : AF_INET6;
            inet_ntop(af, p.src_ip, a, sizeof(a));
            inet_ntop(af, p.dst_ip, b, sizeof(b));
            printf(" ipv%u %s > %s proto=%u ttl=%u", p.ip_version, a, b, p.ip_proto, p.ttl);
            if (p.ip_proto == 6 || p.ip_proto == 17)
                printf(" ports=%u>%u", p.src_port, p.dst_port);
            if (p.ip_proto == 6)
                printf(" flags=0x%02x seq=%u ack=%u", p.tcp_flags, p.tcp_seq, p.tcp_ack);
            if (p.ip_proto == 1 || p.ip_proto == 58)
                printf(" icmp=%u/%u", p.icmp_type, p.icmp_code);
            printf(" payload=%zu", p.payload_len);
        } else {
            printf(" ethertype=0x%04x", p.ethertype);
        }
        putchar('\n');
    }
    fclose(f);
    return rc < 0 ? 1 : 0;
}
