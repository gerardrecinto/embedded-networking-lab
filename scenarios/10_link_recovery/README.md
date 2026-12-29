# Link returns, traffic does not

**TL;DR:** Linux flushes IPv4 routes through a link that goes down, and nothing re-adds a static default route.

## Symptom
Link is UP, the address is there, connect says `Network is unreachable`.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/10_link_recovery/transcript.txt)

## Root cause
Linux flushes IPv4 routes through a link that goes down, and nothing re-adds a static default route.

## Fix
Restore the route when rtnetlink reports carrier (`linkmon --on-up`).

## Regression check
Route is gone after the bounce, and the next bounce recovers on its own. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Link state and address are not reachability. Check the route table.
