# Receive queue overflow

**TL;DR:** A 4 kB socket buffer plus 200 us of work per datagram. The kernel drops what does not fit.

## Symptom
The receiver gets 30 of 5000 datagrams. No error reaches the application.

## Reproduce
```bash
make docker-scenarios          # all twelve
```
`run.sh` in this folder holds the break, the debug commands and the fix.

## Recorded output
- [transcript: commands and real output](../../docs/evidence/07_rx_overflow/transcript.txt)

## Root cause
A 4 kB socket buffer plus 200 us of work per datagram. The kernel drops what does not fit.

## Fix
Size the buffer for the burst and move work off the receive loop.

## Regression check
The counter rises during the fault and all 5000 arrive after it. `run.sh` exits non-zero if any of that stops being true.

## Lesson
`UdpRcvbufErrors` is the counter that tells you the drop was on the host, not the network.
