# Heap read past the buffer

**TL;DR:** The code trusts the IPv4 total length over the number of bytes received.

## Symptom
Garbage in the parsed payload, or a crash far from the cause.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/11_memory/transcript.txt)

## Root cause
The code trusts the IPv4 total length over the number of bytes received.

## Fix
Drop the packet when total length exceeds what arrived.

## Regression check
AddressSanitizer flags the read in bug mode. Fix mode drops the packet. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Every length from the wire is a claim. Check it against what you hold.
