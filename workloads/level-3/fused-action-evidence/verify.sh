#!/bin/bash
# Run at the cod-seed root with Megaparsec 9.8.3 in GHC's package database.
set -euo pipefail
ulimit -s 65536
here=workloads/level-3/fused-action-evidence
old=workloads/level-3/generic-action-architecture
prior=workloads/level-3/native-action-bind
tool=$(realpath "${1:?private booter}")
effects=$(realpath "${2:?archived cod-effects}")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
patch -s --batch --fuzz=0 -o "$out/check.py" "$old/check.py" < "$here/participants.diff"
python3 -B "$out/check.py" "$tool"
bash "$here/tags.sh" "$tool"
bash "$here/checkpoint.sh" "$tool"
patch -s --batch --fuzz=0 -o "$out/grammar.sh" "$prior/grammar.sh" < "$here/application.diff"
bash "$out/grammar.sh" "$effects/papers/examples" "$tool"
bash workloads/level-2/callback-transfers/check.sh "$tool"
bash "$old/verify.sh" "$tool" "$effects"
