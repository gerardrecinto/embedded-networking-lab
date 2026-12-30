# Per-packet cost grows with flows

**TL;DR:** Flow lookup is a linear scan of every flow.

## Symptom
About 1.6 us per packet with 20,000 flows.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/12_performance/transcript.txt)

## Root cause
Flow lookup is a linear scan of every flow.

## Fix
Hash table keyed on the flow tuple.

## Regression check
Fix mode is at least an order of magnitude cheaper per packet. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Profile before guessing: here one function held nearly all the samples.
