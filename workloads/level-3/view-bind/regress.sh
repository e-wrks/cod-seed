#!/bin/bash
# Run the earlier choice and bind paths under the new compiler in fresh private roots.
set -euo pipefail
level=$(dirname "$(dirname "$(realpath "$0")")")
w=$(realpath "${1:?prepared comparison}")
h=$level/boolean-retry
dir=$w/previous
mkdir "$dir"
for name in base test; do
    src=$w/trial
    if [[ $name == base ]]; then src=$w/base; fi
    slot=$dir/$name
    mkdir -p "$slot"/{booter,build/bin,build/lib}
    cp -a "$src/booter/library" "$slot/booter/"
    cp "$src/build/bin/cod-booter" "$slot/build/bin/"
    ln -s "$src/build/bin/clang" "$slot/build/bin/"
    ln -s "$src"/build/lib/libcod-*.a "$slot/build/lib/"
    ln -s "$slot/booter/library" "$slot/build/lib/cod"
done
bash "$h/after-miss/stage.sh" "$dir"
python3 -B "$h/advance/profiles.py" "$dir"
python3 -B "$level/shared-bind/regression.py" "$dir"
python3 -B "$h/advance/check.py" "$dir"
python3 -B "$level/view-bind/bind_checks.py" "$dir"
