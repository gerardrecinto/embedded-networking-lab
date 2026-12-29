#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Run every scenario, keep each transcript, write results/scenarios.json.
cd "$(dirname "$0")/.." || exit 1
mkdir -p results/scenarios
fail=0; json=()
for d in scenarios/*/; do
    n=$(basename "$d"); mkdir -p "results/scenarios/$n"
    if "$d/run.sh" >"results/scenarios/$n/transcript.txt" 2>&1; then s=pass; else s=fail; fail=1; fi
    echo "$s  $n"
    [ $s = fail ] && tail -n 30 "results/scenarios/$n/transcript.txt"
    json+=("{\"name\": \"$n\", \"status\": \"$s\", \"checks\": $(grep -c '^PASS' "results/scenarios/$n/transcript.txt")}")
done
(IFS=,; printf '{"kernel": "%s", "arch": "%s", "scenarios": [%s]}\n' "$(uname -r)" "$(uname -m)" "${json[*]}") > results/scenarios.json
exit $fail
