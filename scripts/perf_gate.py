#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Fail when head is slower than base beyond the tolerance. Both runs must come
from the same machine. usage: perf_gate.py base.json head.json [--tolerance 0.30]"""
import argparse
import json
import sys

# (path, True if larger is better). Tail latency and queue numbers are too noisy to gate.
METRICS = [
    ("parser_mpps.64", True),
    ("parser_mpps.1400", True),
    ("tcp_echo_us.p50", False),
    ("reconnect_us.p50", False),
]


def get(doc, path):
    node = doc["results"]
    for key in path.split("."):
        node = node[key]
    return node


def compare(base, head, tolerance):
    rows = []
    for path, higher in METRICS:
        b, h = get(base, path), get(head, path)
        change = (h - b) / b
        regressed = -change > tolerance if higher else change > tolerance
        rows.append({"metric": path, "base": b, "head": h, "change_pct": round(change * 100, 1), "regressed": regressed})
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base")
    ap.add_argument("head")
    ap.add_argument("--tolerance", type=float, default=0.30)
    args = ap.parse_args()
    with open(args.base) as b, open(args.head) as h:
        rows = compare(json.load(b), json.load(h), args.tolerance)
    print(json.dumps(rows, indent=2))
    return 1 if any(r["regressed"] for r in rows) else 0


if __name__ == "__main__":
    sys.exit(main())
