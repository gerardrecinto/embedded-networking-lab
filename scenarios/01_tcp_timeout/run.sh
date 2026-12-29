#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# TCP connect timeout: a firewall on the server silently drops SYN.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
expect_ok "baseline connect works" echo_once

step "break: drop inbound TCP 7000"
s nft add table ip lab
s nft 'add chain ip lab in { type filter hook input priority 0; }'
s nft add rule ip lab in tcp dport 7000 counter drop

step "symptom"
capture cli eth0 syn-retransmit.pcap
run echo_once 10.0.2.2 3500
stop_capture
expect_fail "connect times out instead of hanging" echo_once

step "debug"
run tcpdump -nn -r "$OUT/syn-retransmit.pcap" tcp port 7000
run s ss -ltn
run s nft list ruleset
[ "$(tcpdump -nr "$OUT/syn-retransmit.pcap" 'tcp[tcpflags] == tcp-syn' 2>/dev/null | wc -l)" -ge 2 ] \
    && pass "capture shows SYN retransmits with no SYN-ACK" || die "no SYN retransmit"

step "fix: remove the drop rule"
s nft delete table ip lab
expect_ok "connect recovers" echo_once
