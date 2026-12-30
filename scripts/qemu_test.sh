#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Boot an ARM64 guest (TCG, no KVM needed), load enlnet and run tests/qemu/init.
# usage: qemu_test.sh [test|gdb]   Runs inside the dev container on an arm64 host.
set -euo pipefail
cd "$(dirname "$0")/.."
mode=${1:-test}
KVER=$(ls /lib/modules | grep -E '\+deb' | head -1)
[ -n "$KVER" ] || { echo "no Debian kernel here: use make docker-qemu" >&2; exit 1; }
W=$(mktemp -d); trap '[ -z "${QPID:-}" ] || kill "$QPID" 2>/dev/null || true; rm -rf "$W"' EXIT
mkdir -p results "$W/root"/{bin,proc,sys,dev,tmp,run,etc}

cp -r kernel/enlnet "$W/mod"
make -s -C "/lib/modules/$KVER/build" M="$W/mod" modules >"$W/kbuild.log" 2>&1 || { cat "$W/kbuild.log"; exit 1; }
cmake -S . -B "$W/build" -DENL_TESTS=OFF >/dev/null && cmake --build "$W/build" -j4 --target echod connectd >/dev/null

R=$W/root
cp tests/qemu/init "$R/init"; chmod +x "$R/init"
cp "$W/mod/enlnet.ko" "$R/"

for a in sh mount dmesg grep cat sleep poweroff insmod rmmod uname mkdir head kill test; do ln -s busybox "$R/bin/$a"; done
copy() { # binary plus its shared libraries
    local f; cp "$1" "$R/bin/$(basename "$1")"
    for f in $(ldd "$1" | grep -o '/[^ )]*'); do mkdir -p "$R$(dirname "$f")"; cp -L "$f" "$R$f"; done
}
for b in /bin/busybox "$(command -v ip)" "$(command -v ethtool)" "$(command -v ping)" "$W/build/echod" "$W/build/connectd"; do copy "$b"; done
(cd "$R" && find . | cpio -o -H newc --quiet | gzip -1) > "$W/initramfs.gz"

args=(-M virt -cpu cortex-a57 -smp 4 -m 768 -nographic -no-reboot -nic none
      -kernel "/boot/vmlinuz-$KVER" -initrd "$W/initramfs.gz")
cmdline="console=ttyAMA0 rdinit=/init panic=-1 slub_debug=FZP"

if [ "$mode" = gdb ]; then
    qemu-system-aarch64 "${args[@]}" -gdb tcp::1234 -append "$cmdline nokaslr enl.gdb" >"$W/serial.log" 2>&1 & QPID=$!
    for _ in $(seq 120); do grep -q '^SECTIONS' "$W/serial.log" && break; sleep 1; done
    read -r _ text data bss < <(grep '^SECTIONS' "$W/serial.log" | tr -d '\r')
    timeout 90 gdb-multiarch -q -batch \
        -ex 'set confirm off' -ex 'set architecture aarch64' -ex 'target remote :1234' \
        -ex "add-symbol-file $W/mod/enlnet.ko $text -s .data $data -s .bss $bss" \
        -ex 'hbreak enlnet_xmit' -ex 'continue' \
        -ex 'bt 1' -ex 'p dev->name' -ex 'p skb->len' -ex 'p ((struct enlnet_priv *)((char *)dev + sizeof(struct net_device)))->peer->name' \
        -ex 'x/14bx skb->data' -ex 'detach' 2>&1 | sed "s#$W#<build>#g" | tee results/gdb-session.txt
    grep -q 'Breakpoint 1, enlnet_xmit' results/gdb-session.txt
    exit
fi

timeout 600 qemu-system-aarch64 "${args[@]}" -append "$cmdline" 2>&1 | tr -d '\r' | tee results/qemu-serial.log | grep -E '^(RESULT|\$|##)' || true
grep -q '^GUEST-DONE' results/qemu-serial.log || { tail -40 results/qemu-serial.log; echo "guest did not finish" >&2; exit 1; }
pass=$(grep -c '^RESULT pass' results/qemu-serial.log); fail=$(grep -c '^RESULT fail' results/qemu-serial.log || true)
printf '{"kernel": "%s", "arch": "arm64", "emulator": "qemu-tcg", "passed": %d, "failed": %d, "tests": [%s]}\n' "$KVER" "$pass" "$fail" \
    "$(sed -n 's/^RESULT \(pass\|fail\) \(.*\)/{"name": "\2", "status": "\1"}/p' results/qemu-serial.log | paste -sd,)" > results/qemu.json
echo "guest tests: $pass passed, $fail failed"
[ "$fail" = 0 ]
