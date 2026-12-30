# IPv6 down, IPv4 fine

**TL;DR:** IPv6 forwarding is off on the router. Neighbor discovery to the router still works, so the first hop looks fine.

## Symptom
IPv6 pings lose 100%. IPv4 is normal.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/04_ipv6/transcript.txt)
- [capture](../../docs/evidence/04_ipv6/ipv6.pcap)

## Root cause
IPv6 forwarding is off on the router. Neighbor discovery to the router still works, so the first hop looks fine.

## Fix
`sysctl net.ipv6.conf.all.forwarding=1`.

## Regression check
IPv6 connect fails and IPv4 passes during the fault, then IPv6 recovers. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Dual stack means two forwarding switches, two route tables and two firewalls. Check each.
