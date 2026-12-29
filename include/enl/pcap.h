/* SPDX-License-Identifier: MIT */
/* Classic pcap reader (microsecond or nanosecond, either byte order). */
#ifndef ENL_PCAP_H
#define ENL_PCAP_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
struct enl_pcap {
    FILE *f;
    int swapped;
    uint32_t linktype;
};
/* 0 on success, -1 if the file is not a pcap. The caller keeps ownership of f. */
int enl_pcap_open(struct enl_pcap *p, FILE *f);
/* 1: frame read into buf, 0: end of file, -1: corrupt or larger than cap. */
int enl_pcap_next(struct enl_pcap *p, uint8_t *buf, size_t cap, size_t *len);
#ifdef __cplusplus
}
#endif
#endif
