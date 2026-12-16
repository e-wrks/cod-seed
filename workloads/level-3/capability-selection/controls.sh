#!/bin/bash
# Root at e2a859b, with Megaparsec 9.8.3 registered for GHC.
set -euo pipefail
ulimit -s 65536
export PYTHONDONTWRITEBYTECODE=1
dir=$(realpath "$(dirname "$0")")
compiler=$(realpath "${1:?private booter}")
effects=$(realpath "${2:-../cod-effects}")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
git -C "$effects" archive c024eba applications/monad papers/examples | tar -xC "$tmp"
examples=$tmp/papers/examples
checked=$PWD/build/checked/bin/cod-booter
bash "$examples/CapabilitySelection.sh" "$PWD" "$checked" baseline
bash "$examples/CapabilitySelection.sh" "$PWD" "$compiler" candidate
bash "$examples/ReceiverChoice.sh" "$PWD" "$checked" --probe
bash "$examples/ReceiverChoice.sh" "$PWD" "$compiler" --probe
bash "$examples/ParserGrouping.sh" "$PWD" "$compiler"
python3 "$dir/../action-receivers/trial/check.py" "$compiler"
bash "$dir/../action-receivers/policy/check.sh" "$compiler"
bash "$dir/../composition/rejection.sh" "$compiler"
for tool in "$checked" "$compiler"; do
    ship=$tmp/applications/monad/shipment.cod
    "$tool" --check-declarations "$ship"
    "$tool" --run "$ship" > "$tmp/actual"
    if test -f "$tmp/reference"; then cmp "$tmp/reference" "$tmp/actual"
    else cp "$tmp/actual" "$tmp/reference"
    fi
done
wc -l "$tmp/actual"
