#!/bin/bash
# Run at the primary root. Only the owners of relocated cells vary in width.
set -euo pipefail
ulimit -s 65536
h=$(realpath "$(dirname "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
for width in 32 64; do
    sed -e "/own region \(g\|n2\|s2\):Arena/s/make region {}/make region(128:UInt64 -> capacity_hint, $width:UInt64 -> ptr_bits) {}/" \
        -e '/action chosen =/a\    (fast.step <- 2:UInt64):void;\n    (wide.step <- 11:UInt64):void;\n    const ref more = make Growth(1048576:UInt64,7:UInt64) in g;' \
        -e '/(text.token <-/i\    const ref growth = make Growth(1048576:UInt64,9:UInt64) in n2;\n    const ref bytes = make Growth(1048576:UInt64,5:UInt64) in s2;' \
        "$h/Pick.cod" >"$d/Run.cod"
    expected=$'7\n16'
    "$tool" --check-declarations "$d/Run.cod"
    "$tool" --emit-c-provider "$d/Run.cod" "$d"
    test "$("$tool" --run "$d/Run.cod")" = "$expected"
    "$tool" "$d/Run.cod" "$d/input.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        workloads/level-3/fixity-expressions/observe_move.c "$d/input.o" build/lib/libcod-runtime.a -o "$d/go"
    "$d/go" >"$d/out" 2>"$d/moves"
    count=$(grep -c '^large move$' "$d/moves")
    echo "width $width, large moves $count, result $(cat "$d/out")"
    test "$count" = 6
    test "$(cat "$d/out")" = "$expected"
done
