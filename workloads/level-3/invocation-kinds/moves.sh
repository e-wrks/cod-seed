#!/bin/bash
# Observe the receiver after selection and the two loans after reception.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "$1")
d=$(mktemp -d "$w/moves.XXXXXXXX")
trap 'rm -r -- "$d"' EXIT
for width in 32 64; do
    sed -e "/own region \(g\|s\|n2\):Arena/s/make region {}/make region(128:UInt64 -> capacity_hint, $width:UInt64 -> ptr_bits) {}/" \
        -e '/    behave @print(70/i\    const ref more = make Growth(1048576:UInt64,7:UInt64) in g;' \
        -e '/    (src.token <-/i\    const ref extra = make Growth(1048576:UInt64,3:UInt64) in n2;\n    const ref bytes = make Growth(1048576:UInt64,9:UInt64) in s;' \
        "$here/Parse.cod" > "$d/Move.cod"
    bash "$here/run.sh" "$w" "$d/Move.cod" --check-declarations
    bash "$here/run.sh" "$w" "$d/Move.cod" --emit-c-provider "$d"
    bash "$here/run.sh" "$w" "$d/Move.cod" --object "$d/input.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        "$here/../fixity-expressions/observe_move.c" "$d/input.o" build/lib/libcod-runtime.a -o "$d/go"
    "$d/go" > "$d/out" 2> "$d/moves"
    count=$(grep -c '^large move$' "$d/moves")
    echo "width $width, large moves $count, steps and offsets $(xargs < "$d/out")"
    test "$count" = 6
    test "$(xargs < "$d/out")" = '70 1 1 1 6 70 7 7 7 12'
done
