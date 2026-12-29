#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Out-of-bounds read from a lying length field. Needs an ASan build: make asan
BIN=${BIN:-$(dirname "$0")/../../build-asan}
set -u
[ -x "$BIN/s11_memory" ] || { echo "run: make asan" >&2; exit 1; }
echo '$ s11_memory bug'
out=$("$BIN/s11_memory" bug 2>&1) && { echo "FAIL: overflow not detected"; exit 1; }
grep -m1 -A5 'ERROR: AddressSanitizer' <<<"$out" || { echo "FAIL: no ASan report"; exit 1; }
echo "PASS: AddressSanitizer catches the read"
echo '$ s11_memory fix'; "$BIN/s11_memory" fix || { echo "FAIL: fix"; exit 1; }
echo "PASS: malformed packet is dropped"
