# Loss and added delay

**TL;DR:** `tc netem` adds 20 ms delay and 10% loss on the router egress.

## Symptom
p50 jumps to 20 ms and some UDP requests never return. TCP still completes, slower.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/06_loss_latency/transcript.txt)

## Root cause
`tc netem` adds 20 ms delay and 10% loss on the router egress.

## Fix
Remove the qdisc.

## Regression check
Loss is non-zero under netem, TCP completes, and loss returns to zero. `run.sh` exits non-zero if any of that stops being true.

## Lesson
UDP shows loss to the app. TCP hides it as latency, so read `TcpRetransSegs` and `tc -s qdisc`.
