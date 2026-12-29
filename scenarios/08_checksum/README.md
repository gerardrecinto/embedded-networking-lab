# Checksum rejects some packets

**TL;DR:** The checksum skips the last byte when the length is odd. RFC 1071 pads it on the right.

## Symptom
Exactly the odd-length datagrams are rejected.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/08_checksum/transcript.txt)

## Root cause
The checksum skips the last byte when the length is odd. RFC 1071 pads it on the right.

## Fix
Add the trailing byte as the high half of a 16-bit word.

## Regression check
Odd lengths are rejected in bug mode and none are rejected in fix mode. `run.sh` exits non-zero if any of that stops being true.

## Lesson
When failures follow a length or alignment pattern, suspect the code, not the wire.
