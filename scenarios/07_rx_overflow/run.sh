#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Receive queue overflow: a slow UDP reader with a small buffer drops datagrams in the kernel.
source "$(dirname "$0")/../lib.sh"
topology
cat > "$OUT/sink.py" <<'P'
import socket, sys, time
rcvbuf, delay = int(sys.argv[1]), float(sys.argv[2])
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
u.setsockopt(socket.SOL_SOCKET, 33, rcvbuf)  # SO_RCVBUFFORCE, needs CAP_NET_ADMIN
u.bind(("0.0.0.0", 7001)); u.settimeout(2)
print("ready", flush=True)
n = 0
try:
    while True:
        u.recv(2048); n += 1; time.sleep(delay)
except TimeoutError:
    print(f"received={n} of 5000")
P
blast() { # rcvbuf delay
    s python3 "$OUT/sink.py" "$1" "$2" > "$OUT/sink.log" & local sink=$!
    for _ in $(seq 50); do grep -q ready "$OUT/sink.log" && break; sleep 0.1; done
    c python3 -c 'import socket
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
for i in range(5000): u.sendto(bytes(512), ("10.0.2.2", 7001))'
    wait $sink; grep received "$OUT/sink.log"
}
step "break: 4 kB buffer, 200 us of work per datagram"
out=$(blast 4096 0.0002); echo "$out"
step "debug: the kernel counts what the application never sees"
run s nstat -asz UdpRcvbufErrors
[[ $out != "received=5000 of 5000" ]] && pass "datagrams dropped at the socket" || die "no drop"
step "fix: size the buffer for the burst and keep work off the receive loop"
out=$(blast 8388608 0); echo "$out"
[[ $out == "received=5000 of 5000" ]] && pass "no loss" || die "still dropping"
