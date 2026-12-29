# SPDX-License-Identifier: MIT
# Shared topology and assertions. Needs root (or a privileged container).
#
#   cli (10.0.1.2, fd00:1::2) -- rtr (.1 / ::1 on both sides) -- srv (10.0.2.2, fd00:2::2)
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BIN=${BIN:-$ROOT/build}
OUT=${OUT:-$ROOT/results/scenarios/$(basename "$(dirname "$(readlink -f "$0")")")}
mkdir -p "$OUT"
PIDS=()

[ "$(id -u)" = 0 ] || { echo "run as root (make scenarios uses a container)" >&2; exit 1; }
[ -x "$BIN/echod" ] || { echo "build first: cmake -B build && cmake --build build" >&2; exit 1; }

cleanup() {
    for p in ${PIDS[@]+"${PIDS[@]}"}; do kill "$p" 2>/dev/null || true; done
    wait 2>/dev/null || true
    for n in cli rtr srv; do ip netns del $n 2>/dev/null || true; rm -rf "/etc/netns/$n"; done
}
trap cleanup EXIT
cleanup

c() { ip netns exec cli "$@"; }
r() { ip netns exec rtr "$@"; }
s() { ip netns exec srv "$@"; }

# print a command and its real output
run() { printf '$ %s\n' "$*"; "$@" 2>&1 || printf '(exit %d)\n' $?; }
step() { printf '\n## %s\n' "$*"; }
pass() { printf 'PASS: %s\n' "$*"; }
die() { printf 'FAIL: %s\n' "$*"; exit 1; }
expect_ok() { local m=$1; shift; "$@" >/dev/null 2>&1 && pass "$m" || die "$m"; }
expect_fail() { local m=$1; shift; "$@" >/dev/null 2>&1 && die "$m" || pass "$m"; }

wire() { # ns_a if_a ns_b if_b
    ip link add "$2" netns "$1" type veth peer name "$4" netns "$3"
    for end in "$1:$2" "$3:$4"; do
        ip netns exec "${end%:*}" ip link set "${end#*:}" up
        # offloads off so captures hold real checksums
        ip netns exec "${end%:*}" ethtool -K "${end#*:}" tx off rx off tso off gso off gro off >/dev/null 2>&1 || true
    done
}

topology() {
    for n in cli rtr srv; do
        ip netns add $n
        ip netns exec $n ip link set lo up
        ip netns exec $n sysctl -qw net.ipv6.conf.default.accept_dad=0 net.ipv6.conf.all.accept_dad=0
    done
    wire cli eth0 rtr rc
    wire rtr rs srv eth0
    c ip addr add 10.0.1.2/24 dev eth0; c ip -6 addr add fd00:1::2/64 dev eth0 nodad
    r ip addr add 10.0.1.1/24 dev rc;   r ip -6 addr add fd00:1::1/64 dev rc nodad
    r ip addr add 10.0.2.1/24 dev rs;   r ip -6 addr add fd00:2::1/64 dev rs nodad
    s ip addr add 10.0.2.2/24 dev eth0; s ip -6 addr add fd00:2::2/64 dev eth0 nodad
    c ip route add default via 10.0.1.1; c ip -6 route add default via fd00:1::1
    s ip route add default via 10.0.2.1; s ip -6 route add default via fd00:2::1
    r sysctl -qw net.ipv4.ip_forward=1 net.ipv6.conf.all.forwarding=1
}

bg() { "$@" & PIDS+=($!); }

echo_server() {
    bg ip netns exec srv "$BIN/echod" 7000 2>"$OUT/echod.log"
    for _ in $(seq 50); do s ss -ltn | grep -q :7000 && return; sleep 0.1; done
    die "echod did not start"
}

capture() { # ns iface file
    bg ip netns exec "$1" tcpdump -i "$2" -U -w "$OUT/$3" 2>/dev/null
    sleep 0.5
}
stop_capture() { sleep 0.3; kill "${PIDS[-1]}" 2>/dev/null || true; wait "${PIDS[-1]}" 2>/dev/null || true; unset 'PIDS[-1]'; }

# one full TCP round trip through the router, with a deadline
echo_once() { c "$BIN/connectd" "${1:-10.0.2.2}" 7000 --count 1 --max-attempts 1 --timeout-ms "${2:-1000}"; }
