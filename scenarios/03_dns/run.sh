#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Name resolution fails while the network is fine: resolv.conf points at the wrong server.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
bg ip netns exec srv dnsmasq --keep-in-foreground --no-resolv --no-hosts --listen-address=10.0.2.2 \
    --bind-interfaces --address=/app.lab/10.0.2.2 --log-queries --log-facility="$OUT/dnsmasq.log"
mkdir -p /etc/netns/cli
echo "nameserver 10.0.2.2" > /etc/netns/cli/resolv.conf
sleep 0.5
expect_ok "baseline: connect by name" echo_once app.lab

step "break: stale resolver address"
printf 'nameserver 10.0.2.99\noptions timeout:1 attempts:1\n' > /etc/netns/cli/resolv.conf

step "symptom and debug"
capture cli eth0 dns.pcap
run c dig +time=1 +tries=1 app.lab
run echo_once app.lab
stop_capture
run c ping -c1 -W1 10.0.2.2
run c cat /etc/resolv.conf
run c dig +short +time=1 @10.0.2.2 app.lab
expect_fail "name lookup fails while IP works" echo_once app.lab

step "fix: point at the live resolver"
echo "nameserver 10.0.2.2" > /etc/netns/cli/resolv.conf
expect_ok "connect by name recovers" echo_once app.lab
