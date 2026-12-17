#!/bin/bash
# Run from the repository root. Compare complete object text and live loans.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
w=$(realpath "$1")
d=$(mktemp -d "$w/measure.XXXXXXXX")
trap 'rm -r -- "$d"' EXIT
ulimit -s 65536
t=$w/trial/build/bin/cod-booter
size -A "$w"/{base,trial}/build/driver.o "$w/base/build/choice/check" | grep '^\.text '
sed -e '/action saved/d' -e 's/saved()/read()/g' "$here/Compare.cod" > "$d/direct"
sed 's/const ref y:.*/const ref y = x;/' "$here/Compare.cod" > "$d/alias"
sed 's/const ref y:.*/const ref y = x; const ref z:const Tree in C = saved();/;s/sameAtom(x, y)/sameAtom(x, z)/' \
    "$here/Compare.cod" > "$d/Intervening.cod"
sed '/return sameAtom/i\    const ref z:const Tree in C = saved();' "$here/Guard.cod" > "$d/third"
cp "$here/Identity.cod" "$d"
measure() {
    bash "$here/run.sh" "$w" "$2" "$3" --lower > "$d/Use.cod"
    "$t" "$d/Use.cod" "$d/Use.o"
    echo "$1 lines $(wc -l < "$d/Use.cod") sites $(grep -c '^val slot' "$d/Use.cod") text $(size -A "$d/Use.o" | awk '$1 == ".text" {print $2}')"
}
measure alias "$d/alias" 11001101
measure direct "$d/direct" 11001101
measure relayed "$here/Compare.cod" 11001101
measure intervening "$d/Intervening.cod" 11001101
measure ordinary "$here/Compare.cod" 11001100
measure guarded "$here/Guard.cod" 12011101
measure third "$d/third" 12012101
for width in 32 64; do
    for choice in Compare Guard Intervening; do
        input=$here/$choice.cod
        if [[ $choice == Compare ]]; then
            settings=11001112
            expected="70 1 1 2 1 0 1"
        elif [[ $choice == Guard ]]; then
            settings=12011102
            expected="70 1 1 2 0 0 0"
        else
            input=$d/Intervening.cod
            settings=11001112
            expected="70 1 1 1 1 2 1 0 1"
        fi
        # Vary just the moving regions. The tree and grammar grow while x is live.
        bash "$here/run.sh" "$w" "$input" "$settings" --lower |
            sed "/^own region [Xg]:Store/s/make region {}/make region(128:UInt64 -> capacity_hint, $width:UInt64 -> ptr_bits) {}/" > "$d/Use.cod"
        "$t" "$d/Use.cod" "$d/Use.o"
        .deps/llvm/bin/clang -O1 -DTRACE_MOVES -Wl,--wrap=mremap "$here/../fixity-expressions/observe_move.c" \
            "$d/Use.o" build/lib/libcod-runtime.a -o "$d/go"
        "$d/go" >"$d/out" 2>"$d/moves"
        moves=$(grep -c '^large move$' "$d/moves")
        actual=$(paste -sd' ' "$d/out")
        echo "$choice $width moves $moves output $actual"
        [[ $moves == 2 && $expected == "$actual" ]]
    done
done
