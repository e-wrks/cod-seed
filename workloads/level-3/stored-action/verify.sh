#!/bin/bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?comparison directory}")
cd "$here/../../.."
ulimit -s 65536
export TMPDIR=$w
size -A "$w"/{base,scope,trial}/build/driver.o | grep '^.text '
for name in base scope trial; do
    for ext in c h; do
        cmp "build/first/cod_providers.$ext" "$w/$name/build/cod_providers.$ext"
    done
    python3 "$here/check.py" "$w/$name/build/bin/cod-booter" "$name"
done
t=$w/trial/build/bin/cod-booter
bash "$here/moves.sh" "$t"
bash "$here/sizes.sh" "$t"
mixed=$here/../mixed-owners
python3 "$mixed/check.py" "$t" trial
bash "$mixed/moves.sh" "$t"
bash "$mixed/earlier.sh" "$t"
