#!/bin/bash
# From the repository root, pass a booter as the first argument.
set -euo pipefail
src=$(dirname "$0")
compiler=${1:-build/checked/bin/cod-booter}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
check() {
    "$compiler" --check-declarations "$1"
    "$compiler" --run "$1" > "$tmp/output"
    diff -u <(printf '%s\n' "$2" "$3") "$tmp/output"
}
check "$src/Capture.cod" 61 0
sed 's/choose(first,second)/either(first, second)/' "$src/Capture.cod" > "$tmp/Inline.cod"
check "$tmp/Inline.cod" 61 0
sed 's/{{ rule():void }}/{{ apply(() => {{ rule():void }}) }}/' "$src/Capture.cod" > "$tmp/Nested.cod"
check "$tmp/Nested.cod" 61 0
check "$src/Offset.cod" 61 41
for width in UInt8 UInt32 UInt64; do
    for neighbour in 0 1 45; do
        sed -e 's/pad:UInt8, //;s/pad <- 7:UInt8; //' \
            -e "s/UInt8/$width/g;s/45:$width/$neighbour:$width/" "$src/Offset.cod" > "$tmp/Direct.cod"
        check "$tmp/Direct.cod" 61 41
        sed 's/choose(first,second)/either(first, second)/' "$tmp/Direct.cod" > "$tmp/Inline.cod"
        check "$tmp/Inline.cod" 61 41
    done
done
# Keep the same local across growth and two synchronous calls.
sed '/^region Grammar/i array Growth[UInt64]:UInt8
/^    action rule =/a\    const ref growth = make Growth(1048576:UInt64, 0:UInt8) in g;\n    defer { behave @print(7:UInt64) };
/^    apply(/p' "$src/Capture.cod" > "$tmp/Moved.cod"
"$compiler" --check-declarations "$tmp/Moved.cod"
"$compiler" "$tmp/Moved.cod" "$tmp/moved.o"
.deps/llvm/bin/clang "$tmp/moved.o" workloads/level-3/fixity-expressions/observe_move.c \
    -Wl,--wrap=mremap "$(dirname "$(realpath "$compiler")")/../lib/libcod-runtime.a" -o "$tmp/moved"
"$tmp/moved" > "$tmp/output"
diff -u <(printf 'result region moved\n61\n61\n7\n0\n') "$tmp/output"
