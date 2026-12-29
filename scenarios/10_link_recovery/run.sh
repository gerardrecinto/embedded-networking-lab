#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Link comes back, traffic does not: Linux flushed the default route on link down.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
expect_ok "baseline" echo_once

step "break: bounce the client link"
run c ip route
c ip link set eth0 down; sleep 0.3; c ip link set eth0 up; sleep 0.3

step "symptom and debug"
run c ip -br link show eth0
run c ip -4 addr show eth0
run c ip route
run c ip -6 addr show eth0
run echo_once
expect_fail "link is up, address is there, traffic fails" echo_once

step "fix: restore the route when rtnetlink reports carrier again"
c ip route add default via 10.0.1.1
bg ip netns exec cli "$BIN/linkmon" --on-up eth0 "ip route replace default via 10.0.1.1" 2>"$OUT/linkmon.log"
sleep 0.5
c ip link set eth0 down; sleep 0.3; c ip link set eth0 up; sleep 1
run cat "$OUT/linkmon.log"
run c ip route
expect_ok "traffic recovers on its own after the next bounce" echo_once
