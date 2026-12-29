#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Regenerate the fuzz seed corpus: one small valid frame per protocol."""
import pathlib
import struct

out = pathlib.Path(__file__).resolve().parent.parent / "fuzz" / "corpus"
out.mkdir(parents=True, exist_ok=True)


def csum(data: bytes) -> int:
    if len(data) % 2:
        data += b"\0"
    s = sum(struct.unpack(f"!{len(data) // 2}H", data))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return ~s & 0xFFFF


def l4(proto: int) -> bytes:
    if proto == 6:
        return struct.pack("!HHIIBBHHH", 40000, 7000, 1, 0, 0x50, 2, 1024, 0, 0)
    if proto == 17:
        return struct.pack("!HHHH", 40000, 7000, 11, 0) + b"hi!"
    return struct.pack("!BBHI", 8 if proto == 1 else 128, 0, 0, 1)


def frame(version: int, proto: int) -> bytes:
    body = l4(proto)
    macs = bytes(range(12))
    if version == 4:
        ip = bytearray(struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(body), 1, 0, 64, proto, 0,
                                   bytes([10, 0, 0, 1]), bytes([10, 0, 0, 2])))
        ip[10:12] = struct.pack("!H", csum(bytes(ip)))
        return macs + b"\x08\x00" + bytes(ip) + body
    ip6 = struct.pack("!IHBB16s16s", 6 << 28, len(body), proto, 64, b"\xfd" * 16, b"\xfe" * 16)
    return macs + b"\x86\xdd" + ip6 + body


for v, p in [(4, 6), (4, 17), (4, 1), (6, 6), (6, 17), (6, 58)]:
    (out / f"ipv{v}_proto{p}").write_bytes(frame(v, p))
