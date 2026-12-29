#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# x86_64 host: cross-compile for ARM64 and run the unit tests under qemu-user.
# Needs g++-aarch64-linux-gnu qemu-user libgtest-dev cmake.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
cmake --build build-arm64 -j4
file build-arm64/echod | grep -q 'ARM aarch64'
ctest --test-dir build-arm64 --output-on-failure
