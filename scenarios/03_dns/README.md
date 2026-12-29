# Name fails, address works

**TL;DR:** `/etc/resolv.conf` points at a resolver that is gone.

## Symptom
Connect by name fails while ping by address works. `dig` times out.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/03_dns/transcript.txt)
- [capture](../../docs/evidence/03_dns/dns.pcap)

## Root cause
`/etc/resolv.conf` points at a resolver that is gone.

## Fix
Point at the live resolver.

## Regression check
`dig` against the live server answers during the fault, and connect by name recovers. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Test the address and the name separately. That one split cuts the search in half.
