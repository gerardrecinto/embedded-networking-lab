#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Take a core from a live echod and read it offline with symbols.
set -euo pipefail
cd "$(dirname "$0")/.."
./build/echod 7100 2>/dev/null & P=$!
trap 'kill $P 2>/dev/null || true' EXIT
sleep 0.5
gcore -o /tmp/echod.core $P >/dev/null
gdb -q -batch -ex bt -ex 'info sharedlibrary' ./build/echod /tmp/echod.core.$P
