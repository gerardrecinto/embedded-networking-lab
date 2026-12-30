#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build and load enlnet on the running kernel. Disposable VM only (CI runner).
set -euo pipefail
cd "$(dirname "$0")/.."
[ "$(id -u)" = 0 ] && [ "${ENL_DISPOSABLE_VM:-}" = 1 ] || { echo "refusing: set ENL_DISPOSABLE_VM=1 and run as root inside a throwaway VM" >&2; exit 1; }
W=$(mktemp -d); trap 'ip netns del peer 2>/dev/null || true; rmmod enlnet 2>/dev/null || true; rm -rf "$W"' EXIT
cp -r kernel/enlnet/. "$W"
make -C "$W" all
dmesg -C
insmod "$W/enlnet.ko"
ip netns add peer; ip link set enl1 netns peer
# keep NetworkManager or systemd-networkd from touching the port
ip addr add 10.9.0.1/24 dev enl0; ip -n peer addr add 10.9.0.2/24 dev enl1
ip link set enl0 up; ip -n peer link set enl1 up; sleep 1
ping -c5 -W2 10.9.0.2
ip netns exec peer ethtool -S enl1
ip netns del peer; rmmod enlnet
if dmesg | grep -E 'WARNING:|BUG[: ]|Oops|Call trace'; then echo "FAIL: kernel complained"; exit 1; fi
mkdir -p results
printf '{"kernel": "%s", "arch": "%s", "status": "pass"}\n' "$(uname -r)" "$(uname -m)" > results/kmod-host.json
