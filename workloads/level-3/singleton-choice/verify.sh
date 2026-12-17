#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
cd "$here/../../.."
w=$(realpath "${1:?comparison directory}")
export TMPDIR=$w
ulimit -s 65536
for stage in base trial; do
    for ext in c h; do
        cmp "build/first/cod_providers.$ext" "$w/$stage/build/cod_providers.$ext"
    done
done
python3 "$here/model.py"
python3 "$here/check.py" "$w"
bash "$here/measure.sh" "$w"
# Recheck the ordinary stored-action paths through the identity build.
previous=$here/../stored-action
python3 "$previous/check.py" "$w/trial/build/bin/cod-booter" trial
bash "$previous/moves.sh" "$w/trial/build/bin/cod-booter"
