#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Linear flow lookup under load. The assertion is a ratio, so it holds on slow and emulated hosts.
BIN=${BIN:-$(dirname "$0")/../../build}
set -eu
ns() { sed -n 's/.*ns_per_packet=//p'; }
echo '$ s12_performance bug'; bug=$("$BIN/s12_performance" bug); echo "$bug"
echo '$ s12_performance fix'; fix=$("$BIN/s12_performance" fix); echo "$fix"
b=$(ns <<<"$bug"); f=$(ns <<<"$fix"); f=$((f > 0 ? f : 1))
[ $((b / f)) -ge 10 ] && echo "PASS: hash lookup is $((b / f))x faster per packet" || { echo "FAIL: ratio $((b / f))"; exit 1; }
