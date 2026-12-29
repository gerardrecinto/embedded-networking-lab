// SPDX-License-Identifier: MIT
// libFuzzer target. Seeds live in fuzz/corpus (see fuzz/README.md).
#include "enl/packet.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct enl_packet p;
    if (enl_parse(data, size, &p) == ENL_OK) {
        volatile uint8_t sink = 0; /* touch the payload so a bad bound trips ASan */
        for (size_t i = 0; i < p.payload_len; i++)
            sink ^= p.payload[i];
        (void)sink;
    }
    return 0;
}
