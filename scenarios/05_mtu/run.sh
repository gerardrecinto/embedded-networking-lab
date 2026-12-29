#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Path MTU black hole: small requests work, large ones stall.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
blob() { c python3 - <<'P'
import socket
s = socket.create_connection(("10.0.2.2", 7000), timeout=3)
data = bytes(100_000); got = 0
s.sendall(data)
while got < len(data):
    chunk = s.recv(65536)
    if not chunk: raise SystemExit(1)
    got += len(chunk)
P
}
expect_ok "baseline 100 kB round trip" blob

step "break: a 1280 byte path inside the router (think tunnel), ICMP 'frag needed' dropped"
# links stay at 1500, so neither end learns about 1280 from its own interface
r ip route replace 10.0.2.0/24 dev rs mtu lock 1280
r ip route replace 10.0.1.0/24 dev rc mtu lock 1280
r nft add table ip lab
r nft 'add chain ip lab out { type filter hook output priority 0; }'
r nft add rule ip lab out icmp type destination-unreachable counter drop

step "symptom and debug"
c ip route flush cache
run echo_once
capture cli eth0 mtu.pcap
run c ping -c1 -W1 -M do -s 1400 10.0.2.2
expect_fail "large transfer stalls" blob
stop_capture
run c ss -tin dst 10.0.2.2
run r ip route
run r nft list ruleset
expect_ok "small message still works" echo_once

step "fix: let ICMP errors through so the sender learns the path MTU"
r nft delete table ip lab
c ip route flush cache
run c ping -c1 -W1 -M do -s 1400 10.0.2.2
run c ip route get 10.0.2.2
expect_ok "large transfer recovers" blob
