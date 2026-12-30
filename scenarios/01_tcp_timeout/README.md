# TCP connect times out

**TL;DR:** A firewall rule drops inbound SYNs. The listener never sees them.

## Symptom
`connectd` gives up with `Connection timed out`. The server looks healthy: `ss -ltn` shows the listener.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/01_tcp_timeout/transcript.txt)
- [capture](../../docs/evidence/01_tcp_timeout/syn-retransmit.pcap)

## Root cause
A firewall rule drops inbound SYNs. The listener never sees them.

## Fix
Remove the drop rule.

## Regression check
Connect returns within the deadline, the capture shows repeated SYNs, and connect recovers after the fix. `run.sh` exits non-zero if any of that stops being true.

## Lesson
Refused means something answered with RST. Timed out means nothing answered. Capture on both sides before blaming the app.
