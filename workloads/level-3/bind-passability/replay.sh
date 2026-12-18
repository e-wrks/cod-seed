#!/bin/bash
set -euo pipefail
ulimit -s 65536
# Projection.cod isolates a historical hosted failure.
ulimit -c 0
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private scratch directory}")
cd "$here/../../.."
python3 -B "$here/verify.py" "$w"
python3 -B "$here/observe.py" "$w"
size -A "$w"/{base,trial}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
