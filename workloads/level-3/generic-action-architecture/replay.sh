#!/bin/bash
# Use the historical callers with updated observations on the private build.
set -euo pipefail
q=workloads/level-3/native-action-bind
a=workloads/level-3/generic-action-architecture
out=$(mktemp -d)
trap 'rm -r -- "$out"' EXIT
patch --batch --fuzz=0 -o "$out/check.py" "$q/check.py" <"$a/observations.diff"
python3 -B "$out/check.py" "$1" "$2"
