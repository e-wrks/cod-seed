#!/bin/bash
# Save both results before changing either target. Only g grows.
set -euo pipefail
ulimit -s 65536
here=$(realpath "$(dirname "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
patch --fuzz=0 -s -o "$d/Opposite.cod" "$here/../action-factory-results/Pick.cod" < "$here/opposite.diff"
"$tool" --check-declarations "$d/Opposite.cod"
"$tool" --emit-c-provider "$d/Opposite.cod" "$d"
expected=$'7\n18\n16\n18'
test "$("$tool" --run "$d/Opposite.cod")" = "$expected"
"$tool" "$d/Opposite.cod" "$d/input.o"
.deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
    workloads/level-3/fixity-expressions/observe_move.c "$d/input.o" build/lib/libcod-runtime.a -o "$d/go"
"$d/go" >"$d/out" 2>"$d/moves"
count=$(grep -c '^large move$' "$d/moves")
echo "large moves $count, offsets $(paste -sd, "$d/out")"
test "$count" = 2
test "$(cat "$d/out")" = "$expected"
