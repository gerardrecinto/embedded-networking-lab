# Small messages work, large ones stall

**TL;DR:** The path inside the router only carries 1280 bytes and ICMP `frag needed` is dropped, so the sender never learns it: a PMTU black hole.

## Symptom
A short echo succeeds. A 100 kB transfer hangs. `ss -ti` shows retransmits with `pmtu:1500`.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/05_mtu/transcript.txt)
- [capture](../../docs/evidence/05_mtu/mtu.pcap)

## Root cause
The path inside the router only carries 1280 bytes and ICMP `frag needed` is dropped, so the sender never learns it: a PMTU black hole.

## Fix
Stop dropping ICMP destination-unreachable.

## Regression check
Large transfer stalls, the drop counter rises, then `ip route get` shows `mtu 1280` and the transfer completes. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Never block ICMP errors wholesale. If small works and big hangs, check path MTU first.
