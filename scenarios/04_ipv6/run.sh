#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# IPv4 works, IPv6 does not: the router stopped forwarding IPv6.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
expect_ok "baseline IPv6 connect" echo_once fd00:2::2

step "break: disable IPv6 forwarding on the router"
r sysctl -qw net.ipv6.conf.all.forwarding=0

step "symptom and debug"
capture rtr rc ipv6.pcap
run c ping -6 -c2 -W1 fd00:2::2
stop_capture
run c ping -4 -c1 -W1 10.0.2.2
run c ip -6 neigh show dev eth0
run r sysctl net.ipv4.ip_forward net.ipv6.conf.all.forwarding
run tcpdump -nn -r "$OUT/ipv6.pcap" icmp6
expect_fail "IPv6 connect fails" echo_once fd00:2::2
expect_ok "IPv4 still works" echo_once 10.0.2.2

step "fix"
r sysctl -qw net.ipv6.conf.all.forwarding=1
expect_ok "IPv6 recovers" echo_once fd00:2::2
