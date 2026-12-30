#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# DHCP renewal fails while the first lease worked: a firewall blocks unicast renews.
source "$(dirname "$0")/../lib.sh"
ip netns add cli; ip netns add srv
wire cli eth0 srv eth0
s ip addr add 10.0.3.1/24 dev eth0
bg ip netns exec srv dnsmasq --keep-in-foreground --port=0 --interface=eth0 --bind-interfaces \
    --dhcp-range=10.0.3.50,10.0.3.60,255.255.255.0,2m --dhcp-leasefile="$OUT/leases" \
    --log-dhcp --log-facility="$OUT/dnsmasq.log"
cat > "$OUT/udhcpc.sh" <<'S'
#!/bin/sh
echo "udhcpc: $1 ip=$ip lease=$lease"
[ "$1" = bound ] && ip addr replace "$ip/$mask" dev "$interface"
exit 0
S
chmod +x "$OUT/udhcpc.sh"
sleep 0.5

step "baseline: discover, offer, request, ack"
capture cli eth0 dhcp.pcap
: > "$OUT/udhcpc.log"
bg ip netns exec cli busybox udhcpc -f -i eth0 -s "$OUT/udhcpc.sh" >>"$OUT/udhcpc.log" 2>&1
CLIENT=${PIDS[-1]}
wait_for() { for _ in $(seq 80); do [ "$(grep -c "$1" "$OUT/udhcpc.log")" -ge "$2" ] && return 0; sleep 0.25; done; return 1; }
wait_for "udhcpc: bound" 1 && pass "lease acquired" || die "no lease"

count() { grep -c "$1" "$OUT/udhcpc.log" || true; }

step "break 1: server firewall drops unicast to UDP 67"
s nft add table ip lab
s nft 'add chain ip lab in { type filter hook prerouting priority -300; }'
s nft add rule ip lab in ip daddr 10.0.3.1 udp dport 67 counter drop
kill -USR1 "$CLIENT"   # renew now instead of waiting for T1
wait_for "udhcpc: renew " 1 || true
step "symptom: the lease survives, so nobody notices"
run grep udhcpc "$OUT/udhcpc.log"
run s nft list chain ip lab in
[ "$(count 'broadcasting renew')" -ge 1 ] && pass "unicast renew lost, client fell back to broadcast" || die "no fallback"

step "break 2: broadcast is blocked too (what a relay or another subnet looks like)"
s nft add rule ip lab in udp dport 67 counter drop
before=$(count 'udhcpc: renew ')
kill -USR1 "$CLIENT"; sleep 5
run tail -n 4 "$OUT/udhcpc.log"
[ "$(count 'udhcpc: renew ')" = "$before" ] && pass "renewal gets no ACK, lease will expire" || die "renew unexpectedly worked"

step "fix: allow DHCP to the server"
s nft delete table ip lab
kill -USR1 "$CLIENT"
wait_for "udhcpc: renew " $((before + 1)) && pass "renewal ACKed" || die "renew still failing"
kill -INT "${PIDS[-2]}" 2>/dev/null || true; sleep 0.3   # flush the capture
run tail -n 8 "$OUT/dnsmasq.log"
