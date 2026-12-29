#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Lossy, slow link: UDP loses data, TCP hides it behind retransmits and latency.
source "$(dirname "$0")/../lib.sh"
topology; echo_server
probe() { c python3 - <<'P'
import socket, time
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.settimeout(0.3)
lost, rtt = 0, []
for i in range(200):
    t = time.monotonic(); u.sendto(i.to_bytes(4, "big"), ("10.0.2.2", 7000))
    try:
        while u.recv(16) != i.to_bytes(4, "big"): pass
        rtt.append((time.monotonic() - t) * 1000)
    except TimeoutError:
        lost += 1
rtt.sort()
print(f"sent=200 lost={lost} p50_ms={rtt[len(rtt)//2]:.1f} p99_ms={rtt[int(len(rtt)*.99)-1]:.1f}")
P
}
step "baseline"; base=$(probe); echo "$base"
step "break: 20 ms and 10% loss toward the server"
r tc qdisc add dev rs root netem delay 20ms loss 10% seed 7
step "symptom and debug"
bad=$(probe); echo "$bad"
run r tc -s qdisc show dev rs
[[ $bad != *" lost=0 "* ]] && pass "loss is visible at the UDP layer" || die "netem had no effect"
expect_ok "TCP still completes, retransmits cover the loss" c "$BIN/connectd" 10.0.2.2 7000 --count 20 --interval-ms 0 --timeout-ms 5000
run r nstat -az TcpRetransSegs
run c nstat -az TcpRetransSegs
step "fix: remove the impairment"
r tc qdisc del dev rs root
good=$(probe); echo "$good"
[[ $good == *" lost=0 "* ]] && pass "no loss after fix" || die "still lossy"
