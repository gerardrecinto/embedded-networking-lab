# DHCP renewal fails late

**TL;DR:** Unicast UDP 67 is dropped. udhcpc falls back to a broadcast rebind, which hides the fault until broadcast cannot reach the server either.

## Symptom
Nothing at first. The lease still renews, then on a harsher path the renewal gets no ACK and the lease runs out.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/02_dhcp_renewal/transcript.txt)
- [capture](../../docs/evidence/02_dhcp_renewal/dhcp.pcap)

## Root cause
Unicast UDP 67 is dropped. udhcpc falls back to a broadcast rebind, which hides the fault until broadcast cannot reach the server either.

## Fix
Allow DHCP to the server.

## Regression check
The unicast drop counter is non-zero, the second break gets no ACK, and renewal is ACKed after the fix. `run.sh` exits non-zero if any of that stops being true.

## Lesson
A fallback can hide a broken primary path. Alert on the fallback, not only on lease loss.
