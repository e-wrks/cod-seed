#!/usr/bin/env bash
# Run after selfcheck in a stage made by stage.sh.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
stage=$(realpath "${1:?staged source directory}")
examples=${2:-}
if [[ -n $examples ]]; then
    examples=$(realpath "$examples")
    repo=$(git -C "$here" rev-parse --absolute-git-dir)
fi
cd "$stage"
ulimit -s 65536
cmp build/{first,second}/cod_providers.h
cmp build/{first,second}/cod_providers.c
python3 "$here/check.py" "$stage"
suite=workloads/level-2
bash "$suite/knowhow/relations/seed.sh"
for tool in build/{,checked/}bin/cod-booter; do
    bash "$suite/call-clauses/check.sh" "$tool"
    bash "$suite/diagnostics/check.sh" "$tool"
    bash "$suite/knowhow/relations/check.sh" "$tool"
    bash "$suite/booter-cli/check-view-declarations.sh" "$tool"
done
bash "$suite/ordering-enum/check.sh"
if [[ -n $examples ]]; then
    # The composition control reads 16e6c8e into its own temporary directory.
    GIT_DIR="$repo" bash workloads/level-3/composition/check.sh "$examples" build/checked/bin/cod-booter
fi
