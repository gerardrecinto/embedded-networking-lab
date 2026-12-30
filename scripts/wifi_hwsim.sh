#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# WPA2 association between two simulated radios (mac80211_hwsim): no real RF.
# Needs a kernel with mac80211_hwsim (Ubuntu: linux-modules-extra-$(uname -r)),
# hostapd, wpasupplicant, iw and root. Run it in a disposable VM.
set -Eeuo pipefail
cd "$(dirname "$0")/.."
[ "$(id -u)" = 0 ] || { echo "run as root in a VM" >&2; exit 1; }
OUT=results/wifi; mkdir -p "$OUT"; W=$(mktemp -d)
cleanup() {
    pkill -F "$W/hostapd.pid" 2>/dev/null || true; pkill -F "$W/wpa.pid" 2>/dev/null || true
    ip netns del sta 2>/dev/null || true; modprobe -r mac80211_hwsim 2>/dev/null || true; rm -rf "$W"
}
trap cleanup EXIT
trap 'echo "FAIL: line $LINENO: $BASH_COMMAND" >&2; tail -n 30 "$OUT"/*.log >&2; iw dev >&2; rfkill list >&2 || true; dmesg | tail -n 15 >&2' ERR
modprobe mac80211_hwsim radios=2
sleep 1
# the two radios just created; hwsim0 is the monitor tap and has no phy80211
mapfile -t RADIOS < <(for n in /sys/class/net/*; do [ -e "$n/phy80211" ] && [[ $(readlink -f "$n/device") == *hwsim* ]] && basename "$n"; done)
[ "${#RADIOS[@]}" -ge 2 ] || { echo "FAIL: expected 2 simulated radios, found ${#RADIOS[@]}" >&2; exit 1; }
AP=${RADIOS[0]}; STA=${RADIOS[1]}
PHY=$(cat "/sys/class/net/$STA/phy80211/name")
# nothing else may own the AP radio: stop service managers and soft blocks
systemctl stop wpa_supplicant 2>/dev/null || true
if command -v nmcli >/dev/null; then nmcli device set "$AP" managed no || true; fi
rfkill unblock wifi 2>/dev/null || true
ip link set "$AP" down
ip netns add sta
iw phy "$PHY" set netns name sta

printf 'interface=%s\nssid=enl-lab\nchannel=1\nhw_mode=g\nwpa=2\nwpa_key_mgmt=WPA-PSK\nrsn_pairwise=CCMP\nwpa_passphrase=lab-passphrase\n' "$AP" > "$W/ap.conf"
hostapd -B -P "$W/hostapd.pid" -f "$OUT/hostapd.log" "$W/ap.conf"
ip addr add 10.8.0.1/24 dev "$AP"

associate() { # passphrase -> 0 once wpa_state=COMPLETED
    pkill -F "$W/wpa.pid" 2>/dev/null || true; sleep 1
    printf 'ctrl_interface=%s/ctrl\nnetwork={\n ssid="enl-lab"\n psk="%s"\n}\n' "$W" "$1" > "$W/sta.conf"
    ip netns exec sta wpa_supplicant -B -P "$W/wpa.pid" -i "$STA" -c "$W/sta.conf" -f "$OUT/wpa.log"
    for _ in $(seq 30); do
        ip netns exec sta wpa_cli -p "$W/ctrl" -i "$STA" status 2>/dev/null | grep -q '^wpa_state=COMPLETED' && return 0
        sleep 0.5
    done
    return 1
}
if associate wrong-passphrase; then echo "FAIL: associated with a wrong passphrase"; exit 1; fi
echo "PASS: wrong passphrase never completes the 4-way handshake"
grep -m3 -E '4-Way Handshake failed|WRONG_KEY|pre-shared key may be incorrect' "$OUT/wpa.log" || true
associate lab-passphrase || { echo "FAIL: no association"; tail -20 "$OUT/wpa.log"; exit 1; }
echo "PASS: associated, wpa_state=COMPLETED"
ip netns exec sta ip addr add 10.8.0.2/24 dev "$STA"
ip netns exec sta ping -c3 -W2 10.8.0.1 | tee "$OUT/ping.txt"
echo "PASS: IP traffic over the simulated radio link"
