#!/bin/bash
# The supported bridge and the historical comparison are separate baselines.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?comparison directory}")
ulimit -s 65536
export TMPDIR=$w
for name in combined trial; do
    cmp "$w/stage/build/first/cod_providers.c" "$w/$name/build/cod_providers.c"
    cmp "$w/stage/build/first/cod_providers.h" "$w/$name/build/cod_providers.h"
done
size -A "$w"/{combined,trial}/build/driver.o | grep '^.text '
python3 "$here/check.py" "$w/stage/build/bin/cod-booter" supported
python3 "$here/check.py" "$w/combined/build/bin/cod-booter" combined
t=$w/trial/build/bin/cod-booter
python3 "$here/check.py" "$t" trial
bash "$here/moves.sh" "$t"
bash "$here/earlier.sh" "$w/combined/build/bin/cod-booter" --combined
bash "$here/earlier.sh" "$t"
