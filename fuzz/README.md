# Fuzzing the parser

**TL;DR:** `make fuzz` runs libFuzzer with ASan and UBSan for 60 seconds, seeded from `corpus/`.

The six seeds are one frame each for TCP, UDP and ICMP on IPv4 and IPv6. `python3 scripts/make_corpus.py` regenerates them. A crash leaves a `crash-*` file: add it to the corpus and write a unit test for it in the same commit.
