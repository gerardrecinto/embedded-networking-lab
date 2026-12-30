#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Data race on a shared ring. Needs a ThreadSanitizer build: make tsan
BIN=${BIN:-$(dirname "$0")/../../build-tsan}
set -u
[ -x "$BIN/s09_queue_race" ] || { echo "run: make tsan" >&2; exit 1; }
echo '$ s09_queue_race bug'
out=$("$BIN/s09_queue_race" bug 2>&1) && { echo "FAIL: race not detected"; exit 1; }
grep -m1 -A6 'WARNING: ThreadSanitizer' <<<"$out" || { echo "FAIL: no TSan report"; exit 1; }
echo "PASS: ThreadSanitizer names the race"
echo '$ s09_queue_race fix'; "$BIN/s09_queue_race" fix || { echo "FAIL: fix"; exit 1; }
echo "PASS: locked queue is clean"
