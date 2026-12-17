#!/bin/bash
# Run from the root. Duplicate the caller only. Both calls reach the same two declarations.
set -euo pipefail
here=$(realpath "$(dirname "$0")")
tool=$(realpath "$1")
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
{
    cat "$here/../scoped-unification/Fees.cod"
    sed 's/^func read(/export func read(/' "$here/move.inc"
} > "$d/Fees.cod"
{
    echo 'using "./Fees.cod" { fee as charge, read as original }'
    echo 'using symbol "std:io" @print'
    sed 's/result <- fee(/result <- charge(/' "$here/move.inc"
    for width in 32 64; do
        echo "behave @print(original($width:UInt64));"
        echo "behave @print(read($width:UInt64));"
    done
} > "$d/Run.cod"
"$tool" --check-declarations "$d/Run.cod"
"$tool" --emit-c-provider "$d/Run.cod" "$d"
"$tool" --run "$d/Run.cod" > "$d/hosted"
"$tool" "$d/Run.cod" "$d/input.o"
.deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
    workloads/level-3/fixity-expressions/observe_move.c "$d/input.o" build/lib/libcod-runtime.a -o "$d/go"
"$d/go" > "$d/output" 2> "$d/moves"
cmp "$d/hosted" "$d/output"
test "$(grep -c '^large move$' "$d/moves")" = 4
test "$(paste -sd ' ' "$d/output")" = '3141 3141 3141 3141'
echo "Four calls with one move each gave $(paste -sd ' ' "$d/output")"
