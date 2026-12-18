#!/bin/bash
set -euo pipefail
ulimit -s 65536
here=$(dirname "$(realpath "$0")")
w=$(realpath "${1:?prepared private directory}")
cd "$here/../../.."
export JOBS=${JOBS:-5}
python3 -B "$here/members.py" "$w"
python3 -B "$here/members.py" "$w" previous
for suite in links ../cap-inclusion/printing ../cap-inclusion/ratings ../cap-inclusion/measure; do
    python3 -B "$here/$suite.py" "$w"
done
size -A "$w"/{base,final}/build/driver.o | grep -E 'driver\.o|^\.text '
sha256sum --quiet -c "$w/preserve"
wc -l "$w/preserve"
