#!/bin/bash
# Original fixtures stay pinned. Only the absent-selection wording changed.
set -euo pipefail
ulimit -s 65536
tool=$(realpath "${1:?private compiler}")
here=$(realpath "$(dirname "$0")")
prior=$here/../capability-selection
trial=$here/../action-receivers/trial
effects=$(realpath "${2:-../cod-effects}")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
python3 -B "$prior/check.py" "$tool"
cp -r "$prior/native" "$tmp/"
sed "s/reject 'selection'/reject 'name binding failed (code 1)'/" "$prior/operator.sh" > "$tmp/operator.sh"
bash "$tmp/operator.sh" "$tool"

# No expectation changes to the older owner, captured target or exit tests.
python3 -B "$trial/check.py" "$tool" Take Fail FirstFails Refused Escape NoAuthority ReadOnly \
    WrongKind WrongOwner MissingEffect Exceptional Move WrongStore WrongWrite NoSupply GenericLimit
bash "$here/../composition/rejection.sh" "$tool"
git -C "$effects" archive ad900fb20c4b99886262b19017240637fa096fec applications/monad papers/examples/ParserGrouping.sh | tar -xC "$tmp"
bash "$tmp/papers/examples/ParserGrouping.sh" "$PWD" "$tool"
ship=$tmp/applications/monad/shipment.cod
for compiler in build/bin/cod-booter build/checked/bin/cod-booter "$tool"; do
    "$compiler" --check-declarations "$ship"
    "$compiler" --run "$ship" > "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" -eq 31
    if [[ -f $tmp/first ]]; then cmp "$tmp/first" "$tmp/actual"; else cp "$tmp/actual" "$tmp/first"; fi
    test "$("$compiler" --run "$here/../declarative/Booleans.cod")" = $'0\n1\n1'
    echo "$compiler shipment 31, Boolean 0 1 1"
done
