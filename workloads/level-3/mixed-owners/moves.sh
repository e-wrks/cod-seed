#!/bin/bash
# Move the receiver before use. Then move the two fixed trees and
# the first invocation's tree while the caller still holds the first view.
set -euo pipefail
h=$(dirname "$(realpath "$0")")
t=$(realpath "$1")
cd "$h/../../.."
d=$(mktemp -d)
trap 'rm -r -- "$d"' EXIT
compare() {
    "$t" --check-declarations "$d/Move.cod"
    "$t" --emit-c-provider "$d/Move.cod" "$d"
    test "$("$t" --run "$d/Move.cod")" = "$2"
    "$t" "$d/Move.cod" "$d/Move.o"
    .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap \
        workloads/level-3/fixity-expressions/observe_move.c "$d/Move.o" build/lib/libcod-runtime.a -o "$d/move"
    "$d/move" > "$d/out" 2> "$d/moves"
    test "$(wc -l < "$d/moves")" = "$3"
    echo "width $width, large moves $(grep -c '^large move$' "$d/moves"), trees $(paste -sd, "$d/out")"
    test "$(grep -c '^large move$' "$d/moves")" = "$1"
    test "$(cat "$d/out")" = "$2"
}
for width in 32 64; do
    sed -e '/^region Area/a array Growth[UInt64]:UInt64' \
        -e "/own region [gefa]:Area/s/make region {}/make region(128:UInt64 -> capacity_hint, $width:UInt64 -> ptr_bits) {}/" \
        -e '/action read =/a\    const ref mg = make Growth(1048576:UInt64,1:UInt64) in g;' \
        -e '/view first :=/a\    const ref me = make Growth(1048576:UInt64,2:UInt64) in e;\n    const ref mf = make Growth(1048576:UInt64,3:UInt64) in f;\n    const ref ma = make Growth(1048576:UInt64,4:UInt64) in a;' \
        "$h/Invoke.cod" > "$d/Move.cod"
    compare 4 $'19\n53\n37\n47' 4
    sed -e '/^region Area/a array Growth[UInt64]:UInt64' \
        -e "/own region g:Area/s/make region {}/make region(128:UInt64 -> capacity_hint, $width:UInt64 -> ptr_bits) {}/" \
        -e '/return { pair.before/i\    assert self.n == 1;' \
        -e '/view input :=/a\    const ref mg = make Growth(1048576:UInt64,1:UInt64) in g;' \
        -e '/view result :=/a\    const ref again = make Growth(2097152:UInt64,2:UInt64) in g;\n    (y.atom <- 47:UInt64):void;' \
        -e 's/after.atom == 37/after.atom == 47/' "$h/LocalRun.cod" > "$d/Move.cod"
    compare 1 '41' 2
done
