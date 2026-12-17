#!/bin/bash
# From the primary root. Relocate the loan between the two written inputs.
set -euo pipefail
here=$(realpath "$(dirname "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
cp "$here/Move.cod" "$d/"
sed 's/100:UInt64/10:UInt64/;s/return a + b/return a * 100:UInt64 + b/' "$here/Fees.cod" >"$d/Fees.cod"
{ sed 's/export func fee/func charge/' "$d/Fees.cod"; tail -n +2 "$d/Move.cod"; } >"$d/Local.cod"
patch -s -o "$d/Inspect.cod" "$here/Pipeline.cod" <"$here/inspect.diff"
for name in Local Move Inspect; do
    "$tool" "$d/$name.cod" "$d/input.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        workloads/level-3/fixity-expressions/observe_move.c "$d/input.o" build/lib/libcod-runtime.a -o "$d/go"
    "$d/go" >"$d/output" 2>"$d/moves"
    count=$(grep -c '^large move$' "$d/moves")
    echo "$name moves $count" $(cat "$d/output")
    if [[ $name == Inspect ]]; then
        test "$count" = 1
        test "$(cat "$d/output")" = 43
    else
        test "$count" = 4
        test "$(paste -sd ' ' "$d/output")" = '3141 3141 329 329'
    fi
done
