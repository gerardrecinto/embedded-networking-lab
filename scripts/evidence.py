#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Merge the CI result files into results/evidence.json."""
import json
import os
import pathlib

res = pathlib.Path(__file__).resolve().parent.parent / "results"
out = {
    "commit": os.environ.get("GITHUB_SHA", "local"),
    "run_url": "{}/{}/actions/runs/{}".format(os.environ.get("GITHUB_SERVER_URL", ""),
                                             os.environ.get("GITHUB_REPOSITORY", ""),
                                             os.environ.get("GITHUB_RUN_ID", "")),
    "jobs": json.loads(os.environ.get("NEEDS", "{}")),
}
for name in ("scenarios", "qemu", "kmod-host", "bench"):
    f = res / f"{name}.json"
    out[name.replace("-", "_")] = json.loads(f.read_text()) if f.exists() else None
res.mkdir(exist_ok=True)
(res / "evidence.json").write_text(json.dumps(out, indent=2) + "\n")
print(json.dumps({k: v is not None for k, v in out.items()}))
