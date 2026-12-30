#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Run build/bench 5 times, keep the median run per metric and record the environment."""
import json
import os
import pathlib
import platform
import statistics
import subprocess
import time

root = pathlib.Path(__file__).resolve().parent.parent
runs = [json.loads(subprocess.check_output([root / "build" / "bench"])) for _ in range(5)]


def median(values):
    if isinstance(values[0], dict):
        return {k: median([v[k] for v in values]) for k in values[0]}
    return statistics.median(values)


cpu = next((l.split(":", 1)[1].strip() for l in open("/proc/cpuinfo") if l.startswith("model name")), "unreported")
out = {
    "environment": {
        "kernel": platform.release(),
        "arch": platform.machine(),
        "cpus": os.cpu_count(),
        "cpu_model": cpu,
        "build": "RelWithDebInfo",
        "runs": len(runs),
        "date": time.strftime("%Y-%m-%d"),
        "host": os.environ.get("ENL_BENCH_HOST", "Linux container, shared virtual machine"),
    },
    "results": median(runs),
    "limits": "Loopback only. No NIC, driver or wire in the path. Shared VM, so expect run to run noise.",
}
(root / "results").mkdir(exist_ok=True)
(root / "results" / "bench.json").write_text(json.dumps(out, indent=2) + "\n")
print(json.dumps(out, indent=2))
