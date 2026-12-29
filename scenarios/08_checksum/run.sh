#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Wrong checksum on odd-length data.
BIN=${BIN:-$(dirname "$0")/../../build}
set -u
echo '$ s08_checksum bug'; "$BIN/s08_checksum" bug | tail -n 4
"$BIN/s08_checksum" bug >/dev/null && { echo "FAIL: bug did not reproduce"; exit 1; }
echo "PASS: receiver rejects odd lengths"
echo '$ s08_checksum fix'; "$BIN/s08_checksum" fix || { echo "FAIL: fix"; exit 1; }
echo "PASS: every datagram accepted"
