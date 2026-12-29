# Concurrent queue corruption

**TL;DR:** Two threads update the queue index with no lock.

## Symptom
Items go missing under load, not every run.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/09_queue_race/transcript.txt)

## Root cause
Two threads update the queue index with no lock.

## Fix
Guard the queue with a mutex.

## Regression check
TSan names the race in bug mode. Fix mode stores all 4000 and is clean. `run.sh` exits non-zero if any of that stops being true.

## Lesson
A passing run proves nothing for a race. ThreadSanitizer reports the two accesses.
